#include "Shell.hpp"
#include "Chart.hpp"
#include "Log.hpp"
#include "Sparkline.hpp"
#include "Ticker.hpp"
#include "model/Format.hpp"
#include "model/Look.hpp"
#include "model/Snapshot.hpp"

#include <glibmm/main.h>
#include <gtkmm/editable.h>
#include <gtkmm/listboxrow.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <ctime>

// Shell_helpers.cpp -- HELPERS. Fetching, painting, saving. Painting reads the
// caches (m_day, m_series) and never writes the model.

namespace stocks {

namespace {

const char* dir_class(int d) { return d > 0 ? "up" : d < 0 ? "down" : "flat"; }

void set_dir_class(Gtk::Widget& w, int d) {
    for (const char* c : {"up", "down", "flat"}) w.remove_css_class(c);
    w.add_css_class(dir_class(d));
}

int local_offset() {
    const std::time_t now = std::time(nullptr);
    std::tm lt{};
    localtime_r(&now, &lt);
    return static_cast<int>(lt.tm_gmtoff);
}

// "^GSPC" -> "GS", "BTC-USD" -> "BT", "AAPL" -> "AA": two letters for the avatar.
std::string initials(const std::string& sym) {
    std::string out;
    for (char c : sym) {
        if (std::isalnum(static_cast<unsigned char>(c))) out += c;
        if (out.size() == 2) break;
    }
    return out.empty() ? "?" : out;
}

}  // namespace

// -- fetching -------------------------------------------------------------------

void Shell::refresh_all() {  // helper: every row's + ticker's 1D quote
    auto syms = m_watch.symbols();
    if (m_show_ticker)
        for (const auto& t : m_ticker_syms)
            if (std::find(syms.begin(), syms.end(), t) == syms.end()) syms.push_back(t);
    // A market being viewed from the ticker, but no longer in it, still refreshes.
    if (!m_sel.empty() && std::find(syms.begin(), syms.end(), m_sel) == syms.end()) syms.push_back(m_sel);
    if (syms.empty()) { update_status(); return; }
    for (const auto& sym : syms) fetch_day(sym);
}

void Shell::fetch_day(const std::string& sym) {  // helper: one 1D quote -> on_day
    ++m_inflight;
    update_status();
    m_quotes.fetch(sym, model::Range::D1,
                   [this, sym](std::optional<model::Series> s, const std::string& err) {
                       on_day(sym, std::move(s), err);
                   });
}

void Shell::paint_ticker() {  // helper: the strip from m_day, and the tile's file
    std::vector<Ticker::Item> items;
    model::Snapshot snap;
    snap.demo = m_quotes.demo();
    snap.updated = m_updated;
    for (const auto& sym : m_ticker_syms) {
        const model::Market* mk = model::find_market(sym);
        Ticker::Item it{sym, mk ? mk->label : sym, "\u2014", "", 0};
        if (auto q = m_day.find(sym); q != m_day.end()) {
            it.price  = model::fmt_price(q->second.price);
            it.change = m_points ? model::fmt_change(q->second.change()) : model::fmt_pct(q->second.change_pct());
            it.dir    = model::direction(q->second.change());
        }
        snap.items.push_back({it.symbol, it.label, it.price, it.change, it.dir});
        items.push_back(std::move(it));
    }
    m_ticker->set_items(std::move(items));
    // The tile shows what the strip shows. Written only once there is a quote,
    // so a start with no network doesn't blank the tile's last good numbers.
    if (m_updated && !model::write_snapshot(m_snapshot_path, snap))
        if (auto lg = log::get(log::Area::Store)) lg->warn("could not write {}", m_snapshot_path);
}

void Shell::restart_timer() {  // helper: m_refresh_secs -> the timer
    m_timer.disconnect();
    if (m_refresh_secs > 0)
        m_timer = Glib::signal_timeout().connect_seconds(
            [this] {
                refresh_all();
                return true;
            },
            static_cast<unsigned>(m_refresh_secs));
}

void Shell::on_day(const std::string& sym, std::optional<model::Series> s, const std::string& err) {  // helper
    m_inflight = std::max(0, m_inflight - 1);
    if (s) {
        m_day[sym] = std::move(*s);
        m_errors.erase(sym);
        m_updated = static_cast<long long>(std::time(nullptr));
        // The 1D chart IS this series: keep them the same.
        if (sym == m_sel && m_range == model::Range::D1) {
            m_series = m_day[sym];
            m_series_key = sym + "|1D";
        }
    } else {
        m_errors[sym] = err;
    }
    paint_row(sym);
    if (std::find(m_ticker_syms.begin(), m_ticker_syms.end(), sym) != m_ticker_syms.end()) paint_ticker();
    if (sym == m_sel) paint_detail();
    update_status();
}

void Shell::select(const std::string& sym) {  // helper: the list + the detail follow
    m_sel = sym;
    m_painting = true;
    Gtk::ListBoxRow* found = nullptr;
    for (auto* w = m_list.get_first_child(); w; w = w->get_next_sibling())
        if (auto* row = dynamic_cast<Gtk::ListBoxRow*>(w); row && row->get_name().raw() == sym) found = row;
    if (found) m_list.select_row(*found);
    else       m_list.unselect_all();
    m_painting = false;

    const auto syms = m_watch.symbols();
    const bool listed = !sym.empty() && m_watch.contains(sym);
    m_act_remove->set_enabled(listed);
    m_act_up->set_enabled(listed && syms.front() != sym);
    m_act_down->set_enabled(listed && syms.back() != sym);
    // A market from the ticker can be viewed without being in the list.
    const bool has = listed || (!sym.empty() && (m_day.count(sym) || model::find_market(sym)));
    m_d_add.set_visible(has && !listed);
    if (has && !listed && !m_day.count(sym)) fetch_day(sym);

    if (!has) {
        m_detail_stack.set_visible_child(m_watch.count() ? "quote" : "empty");
        if (!m_watch.count()) { update_mood(); return; }
    }
    m_detail_stack.set_visible_child("quote");
    paint_detail();
    load_range();
}

void Shell::load_range() {  // helper: the chart's series for m_sel
    if (m_sel.empty()) return;
    const std::string key = m_sel + "|" + model::spec(m_range).label;
    if (key == m_series_key && m_series) { paint_detail(); return; }
    if (m_range == model::Range::D1 && m_day.count(m_sel)) {
        m_series = m_day[m_sel];
        m_series_key = key;
        paint_detail();
        return;
    }
    m_series.reset();
    m_series_key = key;
    m_chart->clear("Loading…");
    paint_detail();
    m_quotes.fetch(m_sel, m_range, [this, key](std::optional<model::Series> s, const std::string& err) {
        if (key != m_series_key) return;   // the user moved on
        if (s) m_series = std::move(*s);
        else   m_chart->clear("Couldn't load the chart" + (err.empty() ? std::string{} : ": " + err));
        paint_detail();
    });
}

// -- painting -------------------------------------------------------------------

void Shell::paint_detail() {  // helper: header, chart, stats from the caches
    m_painting = true;
    for (auto* b : m_range_buttons) b->set_active(b->get_label().raw() == model::spec(m_range).label);
    m_painting = false;
    if (m_sel.empty()) { update_mood(); return; }

    const model::Series* q = nullptr;
    if (auto it = m_day.find(m_sel); it != m_day.end()) q = &it->second;
    else if (m_series) q = &*m_series;

    m_d_symbol.set_text(m_sel);
    if (!q) {
        auto e = m_errors.find(m_sel);
        m_d_name.set_text(e != m_errors.end() ? "Couldn't load: " + e->second : "Loading…");
        m_d_price.set_text("\u2014");
        m_d_change.set_text("");
        m_d_asof.set_text("");
        for (auto& [k, v] : m_stat_values) v->set_text("\u2014");
        if (!m_series) m_chart->clear(e != m_errors.end() ? "No data" : "Loading…");
        update_mood();
        return;
    }

    m_d_name.set_text(q->name);
    m_d_price.set_text(model::fmt_price(q->price));
    const int ddir = model::direction(q->change());
    m_d_change.set_text(model::fmt_change(q->change()) + "  (" + model::fmt_pct(q->change_pct()) + ")");
    set_dir_class(m_d_change, ddir);
    std::string asof;
    if (q->market_time) asof = "As of " + model::fmt_day(q->market_time, q->gmtoffset) + ", " +
                               model::fmt_clock(q->market_time, q->gmtoffset) +
                               (q->tz.empty() ? "" : " " + q->tz);
    if (!q->currency.empty()) asof += (asof.empty() ? "" : "  ·  ") + q->currency;
    if (m_quotes.demo()) asof += "  ·  demo";
    m_d_asof.set_text(asof);

    m_stat_values["Open"]->set_text(model::fmt_price(q->open));
    m_stat_values["High"]->set_text(model::fmt_price(q->day_high));
    m_stat_values["Low"]->set_text(model::fmt_price(q->day_low));
    m_stat_values["Prev Close"]->set_text(model::fmt_price(q->prev_close));
    m_stat_values["Volume"]->set_text(model::fmt_compact(q->volume));
    m_stat_values["52W High"]->set_text(model::fmt_price(q->wk52_high));
    m_stat_values["52W Low"]->set_text(model::fmt_price(q->wk52_low));
    m_stat_values["Exchange"]->set_text(q->exchange.empty() ? "\u2014" : q->exchange);

    const std::string key = m_sel + "|" + model::spec(m_range).label;
    if (m_series && key == m_series_key) {
        const bool day = m_range == model::Range::D1;
        const double ch = day ? m_series->change() : m_series->range_change();
        const double pct = day ? m_series->change_pct() : m_series->range_pct();
        const int dir = model::direction(ch);
        m_chart->set_data(*m_series, m_range, day ? m_series->prev_close : model::kNaN, dir);
        m_chart_caption.set_text(std::string(day ? "Today" : model::spec(m_range).label) + "   " +
                                 model::fmt_change(ch) + "  (" + model::fmt_pct(pct) + ")");
        set_dir_class(m_chart_caption, dir);
    } else {
        m_chart_caption.set_text("");
    }
    update_mood();
}

void Shell::paint_row(const std::string& sym) {  // helper: one row's price, pill, sparkline
    auto it = m_rows.find(sym);
    if (it == m_rows.end()) return;
    RowParts& p = it->second;
    auto q = m_day.find(sym);
    if (q == m_day.end()) {
        auto e = m_errors.find(sym);
        p.name->set_text(e != m_errors.end() ? "Couldn't load" : "Loading…");
        p.price->set_text("\u2014");
        p.pill->set_label("\u2014");
        set_dir_class(*p.pill, 0);
        p.spark->set({}, model::kNaN, 0);
        return;
    }
    const model::Series& s = q->second;
    const int dir = model::direction(s.change());
    p.name->set_text(s.name);
    p.price->set_text(model::fmt_price(s.price));
    p.pill->set_label(m_points ? model::fmt_change(s.change()) : model::fmt_pct(s.change_pct()));
    set_dir_class(*p.pill, dir);
    p.spark->set(s.c, s.prev_close, dir);
}

void Shell::queue_repaint_list() {  // helper: one rebuild per idle
    if (m_repaint_queued) return;
    m_repaint_queued = true;
    Glib::signal_idle().connect_once([this] {
        m_repaint_queued = false;
        repaint_list();
        select(m_watch.contains(m_sel) ? m_sel : std::string{});
    });
}

void Shell::repaint_list() {  // helper: rows from the model, in order
    m_painting = true;
    while (auto* c = m_list.get_first_child()) m_list.remove(*c);
    m_rows.clear();
    for (const auto& sym : m_watch.symbols()) {
        auto* row = Gtk::make_managed<Gtk::ListBoxRow>();
        row->set_name(sym);
        row->set_child(*make_row(sym));
        m_list.append(*row);
        paint_row(sym);
    }
    m_painting = false;
    if (!m_watch.count()) m_detail_stack.set_visible_child("empty");
}

Gtk::Widget* Shell::make_row(const std::string& sym) {  // helper
    auto* box = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 12);

    auto* avatar = Gtk::make_managed<Gtk::Label>(initials(sym));
    avatar->add_css_class("avatar");
    avatar->add_css_class("hue-" + std::to_string(model::look::hue_for(sym)));
    avatar->set_valign(Gtk::Align::CENTER);
    box->append(*avatar);

    auto* names = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 1);
    names->set_hexpand(true);
    names->set_valign(Gtk::Align::CENTER);
    auto* symbol = Gtk::make_managed<Gtk::Label>(sym);
    symbol->add_css_class("row-symbol");
    symbol->set_halign(Gtk::Align::START);
    auto* name = Gtk::make_managed<Gtk::Label>("");
    name->add_css_class("row-name");
    name->set_halign(Gtk::Align::START);
    name->set_ellipsize(Pango::EllipsizeMode::END);
    name->set_max_width_chars(16);
    names->append(*symbol);
    names->append(*name);
    box->append(*names);

    auto* spark = Gtk::make_managed<Sparkline>();
    spark->set_valign(Gtk::Align::CENTER);
    box->append(*spark);

    auto* right = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 3);
    right->set_valign(Gtk::Align::CENTER);
    auto* price = Gtk::make_managed<Gtk::Label>("\u2014");
    price->add_css_class("row-price");
    price->set_halign(Gtk::Align::END);
    auto* pill = Gtk::make_managed<Gtk::Button>("\u2014");
    pill->add_css_class("pill");
    pill->set_halign(Gtk::Align::END);
    pill->set_focus_on_click(false);
    pill->set_tooltip_text("Show changes in points / percent");
    pill->set_action_name("win.points");
    right->append(*price);
    right->append(*pill);
    box->append(*right);

    m_rows[sym] = RowParts{price, name, pill, spark};
    return box;
}

void Shell::update_undo_ui() {  // helper: labels + grey
    m_act_undo->set_enabled(m_journal.can_undo());
    m_act_redo->set_enabled(m_journal.can_redo());
    m_edit_menu->remove_all();
    m_edit_menu->append(m_journal.can_undo() ? "Undo " + m_journal.undo_label() : "Undo", "win.undo");
    m_edit_menu->append(m_journal.can_redo() ? "Redo " + m_journal.redo_label() : "Redo", "win.redo");
}

void Shell::update_mood() {  // helper: window tint from the selection
    int dir = 0;
    const std::string key = m_sel + "|" + model::spec(m_range).label;
    if (m_series && key == m_series_key)
        dir = model::direction(m_range == model::Range::D1 ? m_series->change() : m_series->range_change());
    else if (auto it = m_day.find(m_sel); it != m_day.end())
        dir = model::direction(it->second.change());
    for (const auto& t : model::look::tints()) remove_css_class("tint-" + t);
    add_css_class(std::string("tint-") + model::look::tint_for(dir));
}

void Shell::update_status() {  // helper
    std::string s;
    if (m_inflight > 0) s = "Updating…";
    else if (m_updated == 0 && !m_errors.empty()) s = "Can't reach Yahoo Finance";
    else if (m_updated) s = "Updated " + model::fmt_clock(m_updated, local_offset());
    if (m_refresh_secs == 0) s += s.empty() ? "Auto-refresh off" : " \u00b7 auto-refresh off";
    if (m_quotes.demo()) s = s.empty() ? "Demo quotes" : "Demo · " + s;
    m_status.set_text(s);
    if (!m_errors.empty() && m_updated) {
        m_status.set_tooltip_text(std::to_string(m_errors.size()) + " symbol(s) failed to load. First: " +
                                  m_errors.begin()->first + ": " + m_errors.begin()->second);
    } else if (!m_errors.empty()) {
        m_status.set_tooltip_text(m_errors.begin()->second);
    } else {
        m_status.set_tooltip_text("");
    }
}

void Shell::save() {  // helper: the watchlist file
    model::Saved s;
    s.symbols = m_watch.symbols();
    s.range = model::spec(m_range).label;
    s.show_points = m_points;
    s.refresh_secs = m_refresh_secs;
    s.show_ticker = m_show_ticker;
    s.ticker_scroll = m_ticker_scroll;
    s.ticker = m_ticker_syms;
    s.fresh = false;
    if (!model::save_saved(m_saved_path, s))
        if (auto lg = log::get(log::Area::Store)) lg->warn("could not save {}", m_saved_path);
}

void Shell::show_entry_error(const std::string& msg) {  // helper
    m_entry_error.set_text(msg);
    m_entry_error.set_visible(true);
}

bool Shell::focus_is_text() const {  // helper
    for (const Gtk::Widget* w = get_focus(); w; w = w->get_parent())
        if (dynamic_cast<const Gtk::Editable*>(w)) return true;
    return false;
}

}  // namespace stocks

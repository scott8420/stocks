#include "Shell.hpp"
#include "AboutWindow.hpp"
#include "Log.hpp"
#include "Registry.hpp"
#include "PreferencesDialog.hpp"
#include "ShortcutsDialog.hpp"
#include "Ticker.hpp"

#include <giomm/simpleaction.h>

#include <algorithm>

// Shell_handlers.cpp -- HANDLERS. What a user action actually does. Every
// change to the watchlist is a model::watch:: verb: the one door.

namespace stocks {

// Enter in the symbol box. An unknown symbol must not land in the list, so it
// is checked first: a 1D fetch, and only a quote that came back is added.
void Shell::on_entry_activate() {  // handler
    const auto sym = model::normalize_symbol(m_entry.get_text().raw());
    if (!sym) {
        if (!m_entry.get_text().empty())
            show_entry_error("That doesn't look like a symbol. Try AAPL, ^GSPC or BTC-USD.");
        return;
    }
    if (m_watch.contains(*sym)) {   // already there: go to it
        m_entry.set_text("");
        select(*sym);
        return;
    }
    if (!m_adding.empty()) return;  // one check at a time
    m_adding = *sym;
    m_entry.set_sensitive(false);
    if (auto lg = log::get(log::Area::Shell)) lg->info("checking {}", *sym);
    m_quotes.fetch(*sym, model::Range::D1,
                   [this, want = *sym](std::optional<model::Series> s, const std::string& err) {
                       m_adding.clear();
                       m_entry.set_sensitive(true);
                       if (!s) {
                           show_entry_error("Couldn't find “" + want + "”" +
                                            (err.empty() ? "." : ": " + err));
                           m_entry.grab_focus();
                           return;
                       }
                       // Yahoo answers with its own spelling of the symbol.
                       const std::string got = model::normalize_symbol(s->symbol).value_or(want);
                       m_day[got] = *s;
                       m_errors.erase(got);
                       if (!m_watch.contains(got)) model::watch::add(m_journal, m_watch, got);
                       m_entry.set_text("");
                       repaint_list();
                       select(got);
                   });
}

void Shell::on_row_selected(Gtk::ListBoxRow* row) {  // handler
    if (m_painting || !row) return;
    const std::string sym = row->get_name();
    if (sym != m_sel) select(sym);
}

void Shell::on_remove() {  // handler
    if (m_sel.empty()) return;
    // The neighbour below takes the selection (above when it was the last).
    const auto syms = m_watch.symbols();
    auto it = std::find(syms.begin(), syms.end(), m_sel);
    std::string next;
    if (it != syms.end()) {
        if (it + 1 != syms.end()) next = *(it + 1);
        else if (it != syms.begin()) next = *(it - 1);
    }
    const std::string gone = m_sel;
    if (model::watch::remove(m_journal, m_watch, gone)) {
        if (auto lg = log::get(log::Area::Shell)) lg->info("removed {}", gone);
        repaint_list();
        select(next);
    }
}

void Shell::on_move(int dir) {  // handler
    if (m_sel.empty()) return;
    const bool did = dir < 0 ? model::watch::move_up(m_journal, m_watch, m_sel)
                             : model::watch::move_down(m_journal, m_watch, m_sel);
    if (did) {
        repaint_list();
        select(m_sel);
    }
}

void Shell::on_undo() {  // handler
    const auto r = m_journal.undo();
    if (!r.done) return;
    if (auto lg = log::get(log::Area::Shell)) lg->info("undid: {}", r.label);
    repaint_list();
    std::string want = r.selection.empty() ? m_sel : r.selection.front();
    if (!m_watch.contains(want)) {
        const auto syms = m_watch.symbols();
        want = syms.empty() ? std::string{} : syms.front();
    }
    select(want);
    for (const auto& s : m_watch.symbols())
        if (!m_day.count(s)) { refresh_all(); break; }   // a re-added symbol with no quote yet
}

void Shell::on_redo() {  // handler
    const auto r = m_journal.redo();
    if (!r.done) return;
    if (auto lg = log::get(log::Area::Shell)) lg->info("redid: {}", r.label);
    repaint_list();
    std::string want = r.selection.empty() ? m_sel : r.selection.front();
    if (!m_watch.contains(want)) {
        const auto syms = m_watch.symbols();
        want = syms.empty() ? std::string{} : syms.front();
    }
    select(want);
}

void Shell::on_range(const std::string& label) {  // handler
    const auto r = model::range_from_label(label);
    if (!r) return;
    if (*r != m_range) {
        m_range = *r;
        save();
    }
    load_range();
}

void Shell::on_toggle_pills() {  // handler
    m_points = !m_points;
    if (auto a = std::dynamic_pointer_cast<Gio::SimpleAction>(lookup_action("points")))
        a->change_state(m_points);
    for (const auto& [sym, parts] : m_rows) paint_row(sym);
    save();
}

void Shell::on_refresh() {  // handler
    refresh_all();
    m_series_key.clear();   // the chart refetches too
    load_range();
}

void Shell::on_about() {  // handler
    if (!m_about) m_about = std::make_unique<AboutWindow>(*this, m_quotes.demo());
    m_about->present();
}

void Shell::on_shortcuts() {  // handler
    if (!m_shortcuts) m_shortcuts = std::make_unique<ShortcutsDialog>();
    m_shortcuts->show(*this);
}

void Shell::on_dump_registry() {  // handler
    registry::dump();
}

// Preferences apply live: each change arrives here whole, is applied, saved.
void Shell::on_preferences() {  // handler
    if (!m_prefs)
        m_prefs = std::make_unique<PreferencesDialog>(*this, [this](const PreferencesDialog::Prefs& p) {
            const bool interval_changed = p.refresh_secs != m_refresh_secs;
            m_refresh_secs = p.refresh_secs;
            m_show_ticker = p.show_ticker;
            m_ticker_scroll = p.ticker_scroll;
            m_ticker->set_scroll(m_ticker_scroll);
            m_ticker_syms = p.ticker;
            if (auto lg = log::get(log::Area::Shell))
                lg->info("prefs: refresh {}s, ticker {} ({} market(s))", m_refresh_secs,
                         m_show_ticker ? "on" : "off", m_ticker_syms.size());
            if (interval_changed) restart_timer();
            m_ticker_strip.set_visible(m_show_ticker && !m_ticker_syms.empty());
            for (const auto& s : m_ticker_syms)
                if (!m_day.count(s)) fetch_day(s);
            paint_ticker();
            update_status();
            save();
        });
    m_prefs->show_prefs({m_refresh_secs, m_show_ticker, m_ticker_scroll, m_ticker_syms});
}

// Viewing a market from the ticker that isn't in the list: one click adds it.
void Shell::on_add_viewed() {  // handler
    if (m_sel.empty() || m_watch.contains(m_sel)) return;
    const std::string sym = m_sel;
    if (model::watch::add(m_journal, m_watch, sym)) {
        repaint_list();
        select(sym);
    }
}

}  // namespace stocks

#include "PreferencesDialog.hpp"
#include "Registry.hpp"
#include "model/Watchlist.hpp"
#include "widgets/Widgets.hpp"

#include <gtkmm/headerbar.h>
#include <gtkmm/stringlist.h>

namespace stocks {

namespace {
Gtk::Label* heading(const char* text) {
    auto* l = Gtk::make_managed<Gtk::Label>(text);
    l->add_css_class("pref-heading");
    l->set_halign(Gtk::Align::START);
    return l;
}
Gtk::Box* row(const char* title, const char* sub, Gtk::Widget& control) {
    auto* r = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 12);
    r->add_css_class("pref-row");
    auto* text = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 2);
    text->set_hexpand(true);
    text->set_valign(Gtk::Align::CENTER);
    auto* t = Gtk::make_managed<Gtk::Label>(title);
    t->add_css_class("stat-val");
    t->set_halign(Gtk::Align::START);
    text->append(*t);
    if (sub && *sub) {
        auto* s = Gtk::make_managed<Gtk::Label>(sub);
        s->add_css_class("stat-key");
        s->set_halign(Gtk::Align::START);
        s->set_wrap(true);
        text->append(*s);
    }
    r->append(*text);
    control.set_valign(Gtk::Align::CENTER);
    r->append(control);
    return r;
}
}  // namespace

PreferencesDialog::PreferencesDialog(Gtk::Window& parent, std::function<void(const Prefs&)> on_change)
    : m_on_change(std::move(on_change)) {
    set_name("shell.prefs");
    registry::add("shell.prefs", this);
    set_title("Preferences");
    set_transient_for(parent);
    set_modal(false);
    set_hide_on_close(true);
    set_default_size(460, -1);
    set_resizable(false);
    add_css_class("look");
    add_css_class("tint-flat");

    auto* hb = Gtk::make_managed<Gtk::HeaderBar>();
    set_titlebar(*hb);

    auto* page = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 10);
    page->set_margin(22);

    // Refresh.
    page->append(*heading("REFRESH"));
    auto* refresh_card = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 0);
    refresh_card->add_css_class("glass");
    std::vector<Glib::ustring> labels;
    for (int c : model::refresh_choices()) labels.push_back(model::refresh_label(c));
    m_interval = Gtk::make_managed<Gtk::DropDown>(Gtk::StringList::create(labels));
    m_interval->set_name("shell.prefs.interval");
    m_interval->property_selected().signal_changed().connect([this] { emit(); });
    refresh_card->append(*row("Refresh quotes", "While Stocks is open. Ctrl+R refreshes now.", *m_interval));
    page->append(*refresh_card);

    // Ticker.
    auto* th = heading("MARKET TICKER");
    th->set_margin_top(10);
    page->append(*th);
    auto* ticker_card = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 6);
    ticker_card->add_css_class("glass");
    m_show = Gtk::make_managed<Gtk::Switch>();
    m_show->set_name("shell.prefs.show-ticker");
    m_show->property_active().signal_changed().connect([this] { emit(); });
    ticker_card->append(*row("Show the ticker", "The strip of markets across the top of the window.", *m_show));
    m_scroll = Gtk::make_managed<Gtk::Switch>();
    m_scroll->set_name("shell.prefs.ticker-scroll");
    m_scroll->property_active().signal_changed().connect([this] { emit(); });
    ticker_card->append(*row("Scroll", "A moving marquee. Off: the markets sit still. Hover pauses it.", *m_scroll));
    for (const auto& m : model::markets()) {
        auto* c = Gtk::make_managed<Gtk::CheckButton>();
        c->set_name(std::string("shell.prefs.market.") + m.symbol);
        c->signal_toggled().connect([this] { emit(); });
        ticker_card->append(*row(m.label, (std::string(m.name) == m.label ? m.symbol
                                            : std::string(m.name) + "  ·  " + m.symbol).c_str(), *c));
        m_checks.push_back(c);
    }
    page->append(*ticker_card);
    set_child(*page);
}

PreferencesDialog::~PreferencesDialog() {
    registry::remove(this);
}

void PreferencesDialog::show_prefs(const Prefs& p) {
    m_painting = true;
    const auto& choices = model::refresh_choices();
    for (std::size_t i = 0; i < choices.size(); ++i)
        if (choices[i] == p.refresh_secs) m_interval->set_selected(static_cast<guint>(i));
    m_show->set_active(p.show_ticker);
    m_scroll->set_active(p.ticker_scroll);
    m_scroll->set_sensitive(p.show_ticker);
    const auto& mk = model::markets();
    for (std::size_t i = 0; i < mk.size(); ++i) {
        bool on = false;
        for (const auto& s : p.ticker) on = on || s == mk[i].symbol;
        m_checks[i]->set_active(on);
        m_checks[i]->set_sensitive(p.show_ticker);
    }
    m_painting = false;
    present();
}

void PreferencesDialog::emit() {
    if (m_painting) return;
    Prefs p;
    const auto& choices = model::refresh_choices();
    const guint sel = m_interval->get_selected();
    p.refresh_secs = sel < choices.size() ? choices[sel] : 60;
    p.show_ticker = m_show->get_active();
    p.ticker_scroll = m_scroll->get_active();
    m_scroll->set_sensitive(p.show_ticker);
    const auto& mk = model::markets();
    for (std::size_t i = 0; i < mk.size(); ++i) {
        m_checks[i]->set_sensitive(p.show_ticker);
        if (m_checks[i]->get_active()) p.ticker.push_back(mk[i].symbol);
    }
    if (m_on_change) m_on_change(p);
}

}  // namespace stocks

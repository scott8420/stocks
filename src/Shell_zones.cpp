#include "Shell.hpp"
#include "Chart.hpp"
#include "Ticker.hpp"
#include "model/Format.hpp"

#include <gtkmm/headerbar.h>
#include <gtkmm/separator.h>

#include <ctime>

// Shell_zones.cpp -- ZONES. Construction of the named regions. No behaviour:
// signals connect to handlers (Shell_handlers.cpp) and nothing else.

namespace stocks {

void Shell::build_shell() {  // zone: frame + header + body
    set_title("Stocks");
    set_default_size(1180, 760);
    set_size_request(860, 560);
    add_css_class("look");
    add_css_class("tint-flat");

    auto* hb = Gtk::make_managed<Gtk::HeaderBar>();
    hb->set_show_title_buttons(true);
    auto* title = Gtk::make_managed<Gtk::Label>("Stocks");
    title->add_css_class("title");
    hb->set_title_widget(*title);

    // No refresh button: quotes refresh on the timer (Preferences), and
    // Ctrl+R / F5 / the menu refresh now. The corner is the app's: its
    // symbolic icon, which opens About.
    m_about_button.set_icon_name("stocks-logo-symbolic");
    m_about_button.set_tooltip_text("About Stocks (F1)");
    m_about_button.set_action_name("win.about");
    hb->pack_start(m_about_button);

    m_menu_button.set_icon_name("open-menu-symbolic");
    m_menu_button.set_tooltip_text("Menu");
    m_menu_button.set_menu_model(build_menu());
    m_menu_button.set_primary(true);
    hb->pack_end(m_menu_button);
    set_titlebar(*hb);

    // The ticker strip across the top: the big markets, from Preferences.
    m_ticker = std::make_unique<Ticker>();
    m_ticker->signal_activated().connect([this](const std::string& sym) { select(sym); });
    m_ticker_strip.add_css_class("ticker-strip");
    m_ticker_strip.append(*m_ticker);
    m_root.append(m_ticker_strip);

    build_sidebar();
    build_detail();
    m_body.set_vexpand(true);
    m_body.append(m_sidebar);
    m_body.append(m_detail_stack);
    m_root.append(m_body);
    set_child(m_root);
}

void Shell::build_sidebar() {  // zone: brand, entry, list, foot
    m_sidebar.add_css_class("sidebar-pane");
    m_sidebar.set_size_request(380, -1);
    m_sidebar.set_hexpand(false);

    auto* head = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 0);
    head->set_margin_start(20);
    head->set_margin_end(16);
    head->set_margin_top(6);
    head->set_margin_bottom(10);
    m_brand.set_text("Stocks");
    m_brand.add_css_class("brand");
    m_brand.set_halign(Gtk::Align::START);
    const std::time_t now = std::time(nullptr);
    std::tm lt{};
    localtime_r(&now, &lt);
    m_brand_date.set_text(model::fmt_long_date(static_cast<long long>(now), static_cast<int>(lt.tm_gmtoff)));
    m_brand_date.add_css_class("brand-date");
    m_brand_date.set_halign(Gtk::Align::START);
    head->append(m_brand);
    head->append(m_brand_date);

    m_entry.add_css_class("symbol-entry");
    m_entry.set_placeholder_text("Add a symbol: AAPL, ^GSPC, BTC-USD");
    m_entry.set_icon_from_icon_name("list-add-symbolic", Gtk::Entry::IconPosition::PRIMARY);
    m_entry.set_margin_top(12);
    m_entry.signal_activate().connect(sigc::mem_fun(*this, &Shell::on_entry_activate));
    m_entry.signal_changed().connect([this] { m_entry_error.set_visible(false); });
    head->append(m_entry);

    m_entry_error.add_css_class("entry-error");
    m_entry_error.set_halign(Gtk::Align::START);
    m_entry_error.set_wrap(true);
    m_entry_error.set_margin_top(6);
    m_entry_error.set_visible(false);
    head->append(m_entry_error);
    m_sidebar.append(*head);

    m_list.add_css_class("watchlist");
    m_list.set_selection_mode(Gtk::SelectionMode::SINGLE);
    m_list.signal_row_selected().connect(sigc::mem_fun(*this, &Shell::on_row_selected));
    m_list_scroll.set_policy(Gtk::PolicyType::NEVER, Gtk::PolicyType::AUTOMATIC);
    m_list_scroll.set_vexpand(true);
    m_list_scroll.set_child(m_list);
    m_sidebar.append(m_list_scroll);

    m_foot.add_css_class("sidebar-foot");
    m_foot.set_spacing(6);
    auto icon_btn = [](widgets::Button& b, const char* icon, const char* tip, const char* action) {
        b.set_icon_name(icon);
        b.add_css_class("ghost");
        b.set_tooltip_text(tip);
        b.set_action_name(action);
    };
    icon_btn(m_remove_button, "list-remove-symbolic", "Remove the selected symbol (Delete)", "win.remove");
    icon_btn(m_up_button, "go-up-symbolic", "Move up (Alt+Up)", "win.move-up");
    icon_btn(m_down_button, "go-down-symbolic", "Move down (Alt+Down)", "win.move-down");
    m_foot.append(m_remove_button);
    m_foot.append(m_up_button);
    m_foot.append(m_down_button);
    m_status.add_css_class("status");
    m_status.set_hexpand(true);
    m_status.set_halign(Gtk::Align::END);
    m_status.set_ellipsize(Pango::EllipsizeMode::END);
    m_foot.append(m_status);
    m_sidebar.append(m_foot);
}

void Shell::build_detail() {  // zone: empty page + quote page
    m_detail_stack.set_hexpand(true);
    m_detail_stack.set_vexpand(true);
    m_detail_stack.set_transition_type(Gtk::StackTransitionType::CROSSFADE);

    // Nothing to show: an empty watchlist.
    m_empty_page.set_valign(Gtk::Align::CENTER);
    m_empty_page.set_halign(Gtk::Align::CENTER);
    m_empty_page.set_spacing(10);
    auto* icon = Gtk::make_managed<Gtk::Image>();
    icon->set_from_icon_name("stocks-logo");
    icon->set_pixel_size(128);
    m_empty_page.append(*icon);
    auto* t = Gtk::make_managed<Gtk::Label>("Your watchlist is empty");
    t->add_css_class("hero-title");
    m_empty_page.append(*t);
    auto* s = Gtk::make_managed<Gtk::Label>("Type a symbol in the box on the left and press Enter.");
    s->add_css_class("hero-sub");
    m_empty_page.append(*s);
    m_detail_stack.add(m_empty_page, "empty");

    // The quote.
    m_quote_page.set_margin_start(32);
    m_quote_page.set_margin_end(32);
    m_quote_page.set_margin_top(8);
    m_quote_page.set_margin_bottom(28);
    m_quote_page.set_spacing(14);

    auto* top = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 0);
    auto* names = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 2);
    names->set_hexpand(true);
    m_d_symbol.add_css_class("detail-symbol");
    m_d_symbol.set_halign(Gtk::Align::START);
    m_d_name.add_css_class("detail-name");
    m_d_name.set_halign(Gtk::Align::START);
    m_d_name.set_ellipsize(Pango::EllipsizeMode::END);
    auto* sym_row = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 12);
    sym_row->append(m_d_symbol);
    m_d_add.set_label("Add to Watchlist");
    m_d_add.add_css_class("ghost");
    m_d_add.set_valign(Gtk::Align::CENTER);
    m_d_add.set_visible(false);
    m_d_add.signal_clicked().connect(sigc::mem_fun(*this, &Shell::on_add_viewed));
    sym_row->append(m_d_add);
    names->append(*sym_row);
    names->append(m_d_name);
    top->append(*names);

    auto* prices = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 2);
    m_d_price.add_css_class("detail-price");
    m_d_price.set_halign(Gtk::Align::END);
    m_d_change.add_css_class("detail-change");
    m_d_change.set_halign(Gtk::Align::END);
    m_d_asof.add_css_class("detail-asof");
    m_d_asof.set_halign(Gtk::Align::END);
    prices->append(m_d_price);
    prices->append(m_d_change);
    prices->append(m_d_asof);
    top->append(*prices);
    m_quote_page.append(*top);

    // The ranges: a linked row of toggles. They show m_range; clicking one
    // fires win.range(label), so a key and a click take the same road.
    auto* bar_row = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 12);
    m_range_bar.add_css_class("range-bar");
    m_range_bar.set_spacing(2);
    m_range_bar.set_halign(Gtk::Align::START);
    for (const auto& r : model::ranges()) {
        auto* b = Gtk::make_managed<widgets::ToggleButton>(
            widgets::unregistered, std::string("shell.detail.range.") + r.label, r.label);
        const std::string label = r.label;
        b->signal_clicked().connect([this, b, label] {
            if (m_painting) return;
            if (!b->get_active()) { b->set_active(true); return; }   // a radio: no "none"
            on_range(label);
        });
        m_range_bar.append(*b);
        m_range_buttons.push_back(b);
    }
    bar_row->append(m_range_bar);
    m_chart_caption.add_css_class("chart-caption");
    m_chart_caption.set_hexpand(true);
    m_chart_caption.set_halign(Gtk::Align::END);
    bar_row->append(m_chart_caption);
    m_quote_page.append(*bar_row);

    m_chart = std::make_unique<Chart>();
    m_chart_card.add_css_class("glass");
    m_chart_card.set_vexpand(true);
    m_chart_card.append(*m_chart);
    m_quote_page.append(m_chart_card);

    // Stats: a glass card with two rows of four.
    m_stats.add_css_class("glass");
    m_stats.set_column_homogeneous(true);
    m_stats.set_row_spacing(10);
    m_stats.set_column_spacing(18);
    const char* keys[] = {"Open", "High", "Low", "Prev Close", "Volume", "52W High", "52W Low", "Exchange"};
    for (int i = 0; i < 8; ++i) {
        auto* cell = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 2);
        auto* k = Gtk::make_managed<Gtk::Label>(keys[i]);
        k->add_css_class("stat-key");
        k->set_halign(Gtk::Align::START);
        auto* v = Gtk::make_managed<Gtk::Label>("\u2014");
        v->add_css_class("stat-val");
        v->set_halign(Gtk::Align::START);
        v->set_ellipsize(Pango::EllipsizeMode::END);
        cell->append(*k);
        cell->append(*v);
        m_stats.attach(*cell, i % 4, i / 4);
        m_stat_values[keys[i]] = v;
    }
    m_quote_page.append(m_stats);

    m_quote_scroll.set_policy(Gtk::PolicyType::NEVER, Gtk::PolicyType::AUTOMATIC);
    m_quote_scroll.set_child(m_quote_page);
    m_detail_stack.add(m_quote_scroll, "quote");
}

Glib::RefPtr<Gio::Menu> Shell::build_menu() {  // zone: the hamburger model
    auto menu = Gio::Menu::create();

    m_edit_menu = Gio::Menu::create();
    m_edit_menu->append("Undo", "win.undo");
    m_edit_menu->append("Redo", "win.redo");
    menu->append_section(m_edit_menu);

    auto list = Gio::Menu::create();
    list->append("Add a Symbol", "win.find");
    list->append("Remove Symbol", "win.remove");
    list->append("Refresh", "win.refresh");
    list->append("Show Changes in Points", "win.points");
    menu->append_section(list);

    auto help = Gio::Menu::create();
    help->append("Preferences", "win.preferences");
    help->append("Keyboard Shortcuts", "win.shortcuts");
    help->append("About Stocks", "win.about");
    help->append("Quit", "win.quit");
    menu->append_section(help);
    return menu;
}

}  // namespace stocks

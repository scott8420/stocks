#include "AboutWindow.hpp"
#include "Registry.hpp"
#include "widgets/Widgets.hpp"

#include <gtkmm/headerbar.h>
#include <gtkmm/linkbutton.h>
#include <gtkmm/stackswitcher.h>

namespace stocks {

namespace {

constexpr const char* kVersion = "0.4.1";

Gtk::Label* text(const std::string& s, const char* css, bool wrap = true) {
    auto* l = Gtk::make_managed<Gtk::Label>(s);
    if (css) l->add_css_class(css);
    l->set_wrap(wrap);
    l->set_justify(Gtk::Justification::CENTER);
    l->set_max_width_chars(46);
    return l;
}

// A block in the Credits / Acknowledgments tabs: a heading and its lines.
Gtk::Box* block(const char* title, const std::vector<std::pair<std::string, std::string>>& lines) {
    auto* b = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 4);
    b->add_css_class("glass");
    auto* h = Gtk::make_managed<Gtk::Label>(title);
    h->add_css_class("pref-heading");
    h->set_halign(Gtk::Align::START);
    b->append(*h);
    for (const auto& [what, who] : lines) {
        auto* r = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 12);
        auto* a = Gtk::make_managed<Gtk::Label>(what);
        a->add_css_class("stat-val");
        a->set_halign(Gtk::Align::START);
        a->set_hexpand(true);
        a->set_xalign(0);
        auto* c = Gtk::make_managed<Gtk::Label>(who);
        c->add_css_class("stat-key");
        c->set_halign(Gtk::Align::END);
        c->set_xalign(1);
        c->set_wrap(true);
        c->set_max_width_chars(28);
        r->append(*a);
        r->append(*c);
        b->append(*r);
    }
    return b;
}

Gtk::Box* page_box() {
    auto* p = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 12);
    p->set_margin_top(6);
    return p;
}

}  // namespace

AboutWindow::AboutWindow(Gtk::Window& parent, bool demo) {
    set_name("shell.about");
    registry::add("shell.about", this);

    set_title("About Stocks");
    set_modal(true);
    set_resizable(false);
    set_default_size(460, 560);
    set_transient_for(parent);
    set_hide_on_close(true);
    add_css_class("look");
    add_css_class("tint-flat");

    auto* hb = Gtk::make_managed<Gtk::HeaderBar>();
    hb->set_show_title_buttons(true);
    set_titlebar(*hb);

    auto* root = Gtk::make_managed<widgets::Box>(widgets::unregistered, "shell.about.page",
                                                 Gtk::Orientation::VERTICAL);
    root->set_spacing(12);
    root->set_margin_start(24);
    root->set_margin_end(24);
    root->set_margin_bottom(22);

    auto* stack = Gtk::make_managed<widgets::Stack>(widgets::unregistered, "shell.about.tabs");
    stack->set_transition_type(Gtk::StackTransitionType::CROSSFADE);
    stack->set_vhomogeneous(false);
    auto* tabs = Gtk::make_managed<Gtk::StackSwitcher>();
    tabs->set_stack(*stack);
    tabs->set_halign(Gtk::Align::CENTER);
    tabs->add_css_class("tabs");

    // -- About -----------------------------------------------------------------
    auto* about = page_box();
    auto* logo = Gtk::make_managed<widgets::Image>(widgets::unregistered, "shell.about.logo");
    logo->set_from_icon_name("stocks-logo");   // the bundle's own name: never shadowed by an installed icon
    logo->set_pixel_size(128);
    about->append(*logo);
    about->append(*text("Stocks", "hero-title", false));
    about->append(*text(std::string("Version ") + kVersion, "hero-sub", false));
    about->append(*text("A colourful stock tracker for GNOME: a watchlist to glance at, "
                        "a chart to read, the big markets ticking across the top.", "detail-name"));
    about->append(*text(demo ? "Demo mode: the quotes are made up, for looking at the app offline."
                             : "Quotes from Yahoo Finance's public chart data. Prices may be delayed. "
                               "Not investment advice.", "detail-asof"));
    auto* link = Gtk::make_managed<Gtk::LinkButton>("https://github.com/scott8420/stocks", "github.com/scott8420/stocks");
    link->set_halign(Gtk::Align::CENTER);
    about->append(*link);
    about->append(*text("MIT License  ·  © 2026 Scott", "detail-asof", false));
    stack->add(*about, "about", "About");

    // -- Credits -----------------------------------------------------------------
    auto* credits = page_box();
    credits->append(*block("CREATED BY", {{"Scott", "design, direction"}}));
    credits->append(*block("WRITTEN WITH", {{"Claude (Anthropic)", "code, icon, docs"}}));
    credits->append(*block("BUILT ON", {{"Cairn", "Scott's gtkmm-4 seed: the split shell, the undo journal, "
                                                  "the look, the shortcut registry"}}));
    stack->add(*credits, "credits", "Credits");

    // -- Acknowledgments -----------------------------------------------------------
    auto* ack = page_box();
    ack->append(*block("LIBRARIES", {
        {"GTK 4 / gtkmm 4", "LGPL-2.1-or-later"},
        {"libsoup 3", "LGPL-2.0-or-later"},
        {"GLib / GIO", "LGPL-2.1-or-later"},
        {"Cairo / Pango", "LGPL / MPL"},
        {"spdlog", "MIT, Gabi Melman"},
        {"nlohmann/json", "MIT, Niels Lohmann"},
    }));
    ack->append(*block("DATA", {{"Yahoo Finance", "quotes and charts, unofficial public endpoint; "
                                                  "not affiliated"}}));
    ack->append(*block("THANKS", {{"The GNOME project", "the platform and its HIG"}}));
    stack->add(*ack, "acknowledgments", "Acknowledgments");

    root->append(*tabs);
    root->append(*stack);

    auto* close_btn = Gtk::make_managed<widgets::Button>(widgets::unregistered, "shell.about.close", "Close");
    close_btn->add_css_class("ghost");
    close_btn->set_halign(Gtk::Align::CENTER);
    close_btn->set_valign(Gtk::Align::END);
    close_btn->set_vexpand(true);
    close_btn->signal_clicked().connect([this]() { close(); });
    root->append(*close_btn);

    set_child(*root);
}

AboutWindow::~AboutWindow() {
    registry::remove(this);
}

void AboutWindow::show_tab(const char* name) {
    if (auto* root = get_child())
        for (auto* w = root->get_first_child(); w; w = w->get_next_sibling())
            if (auto* s = dynamic_cast<Gtk::Stack*>(w)) s->set_visible_child(name);
    present();
}

}  // namespace stocks

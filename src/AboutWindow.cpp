#include "AboutWindow.hpp"
#include "Registry.hpp"
#include "widgets/Widgets.hpp"

#include <gtkmm/headerbar.h>

namespace stocks {

AboutWindow::AboutWindow(Gtk::Window& parent, bool demo) {
    set_name("shell.about");
    registry::add("shell.about", this);

    set_title("About Stocks");
    set_modal(true);
    set_resizable(false);
    set_default_size(380, 380);
    set_transient_for(parent);
    set_hide_on_close(true);
    add_css_class("look");
    add_css_class("tint-flat");

    auto* hb = Gtk::make_managed<Gtk::HeaderBar>();
    hb->set_show_title_buttons(true);
    set_titlebar(*hb);

    auto* page = Gtk::make_managed<widgets::Box>(widgets::unregistered, "shell.about.page",
                                                 Gtk::Orientation::VERTICAL);
    page->set_spacing(10);
    page->set_margin(24);
    page->set_halign(Gtk::Align::CENTER);

    auto* logo = Gtk::make_managed<widgets::Image>(widgets::unregistered, "shell.about.logo");
    logo->set_from_icon_name("io.github.scott8420.Stocks");
    logo->set_pixel_size(128);
    page->append(*logo);

    auto* name = Gtk::make_managed<widgets::Label>(widgets::unregistered, "shell.about.name", "Stocks");
    name->add_css_class("hero-title");
    page->append(*name);

    auto* ver = Gtk::make_managed<widgets::Label>(widgets::unregistered, "shell.about.version",
                                                  "Version 0.1.0");
    ver->add_css_class("hero-sub");
    page->append(*ver);

    auto* note = Gtk::make_managed<widgets::Label>(widgets::unregistered, "shell.about.note");
    note->set_wrap(true);
    note->set_justify(Gtk::Justification::CENTER);
    note->set_max_width_chars(44);
    note->add_css_class("detail-asof");
    note->set_text(demo ? "Demo mode: the quotes are made up, for looking at the app offline."
                        : "Quotes from Yahoo Finance's public chart data. Prices may be delayed. "
                          "Not investment advice.");
    page->append(*note);

    auto* close_btn = Gtk::make_managed<widgets::Button>(widgets::unregistered, "shell.about.close", "Close");
    close_btn->add_css_class("ghost");
    close_btn->set_halign(Gtk::Align::CENTER);
    close_btn->set_margin_top(8);
    close_btn->signal_clicked().connect([this]() { close(); });
    page->append(*close_btn);

    set_child(*page);
}

AboutWindow::~AboutWindow() {
    registry::remove(this);
}

}  // namespace stocks

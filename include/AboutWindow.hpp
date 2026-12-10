#pragma once
#include <gtkmm/window.h>

// AboutWindow -- a custom Gtk::Window (Gtk::AboutDialog is deprecated in
// GTK4) with three tabs: About, Credits, Acknowledgments. Opened as a
// hide-on-close singleton: Shell builds it once and re-presents it, so its
// named children never re-register (Cairn's dialog-lifetime stone). The icon
// is the full-colour app icon from the compiled-in gresource bundle.
namespace stocks {

class AboutWindow : public Gtk::Window {
public:
    AboutWindow(Gtk::Window& parent, bool demo);
    ~AboutWindow() override;
    void show_tab(const char* name);   // "about" / "credits" / "acknowledgments"
};

}  // namespace stocks

#pragma once
#include <gtkmm/window.h>

// AboutWindow -- a custom Gtk::Window (Gtk::AboutDialog is deprecated in
// GTK4), opened as a hide-on-close singleton: Shell builds it once and
// re-presents it, so its named children never re-register (Cairn's
// dialog-lifetime stone). The icon is the full-colour app icon, resolved from
// the compiled-in gresource bundle.
namespace stocks {

class AboutWindow : public Gtk::Window {
public:
    AboutWindow(Gtk::Window& parent, bool demo);
    ~AboutWindow() override;
};

}  // namespace stocks

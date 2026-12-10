#pragma once
// PreferencesDialog -- how often to refresh, and the ticker: on or off, which
// markets. A hide-on-close singleton like About (Cairn's dialog-lifetime
// stone). Changes apply live: every toggle calls `on_change` with the whole
// Prefs, and the Shell applies and saves them. No OK / Cancel.
#include <gtkmm/checkbutton.h>
#include <gtkmm/dropdown.h>
#include <gtkmm/switch.h>
#include <gtkmm/window.h>

#include <functional>
#include <string>
#include <vector>

namespace stocks {

class PreferencesDialog : public Gtk::Window {
public:
    struct Prefs {
        int                      refresh_secs = 60;
        bool                     show_ticker = true;
        bool                     ticker_scroll = true;
        std::vector<std::string> ticker;   // market symbols, catalog order
    };

    PreferencesDialog(Gtk::Window& parent, std::function<void(const Prefs&)> on_change);
    ~PreferencesDialog() override;

    void show_prefs(const Prefs& p);   // paint from p, then present

private:
    void emit();

    std::function<void(const Prefs&)> m_on_change;
    Gtk::DropDown*                    m_interval = nullptr;
    Gtk::Switch*                      m_show = nullptr;
    Gtk::Switch*                      m_scroll = nullptr;
    std::vector<Gtk::CheckButton*>    m_checks;   // catalog order
    bool                              m_painting = false;
};

}  // namespace stocks

#pragma once
#include <gtkmm/application.h>

// App -- the Gtk::Application. Thin: stands up logging in create(), reads
// --demo, builds the one Shell on activate. (Cairn: main -> App::create() -> Shell.)
namespace stocks {

class Shell;

class App : public Gtk::Application {
public:
    static Glib::RefPtr<App> create();

protected:
    App();
    void on_activate() override;
    void on_startup() override;   // accelerators, driven from model::shortcut_registry()

private:
    int    on_local_options(const Glib::RefPtr<Glib::VariantDict>& options);
    Shell& ensure_shell();        // one window, ever

    Shell* m_shell = nullptr;     // owned by the application via add_window
    bool   m_demo = false;        // --demo or STOCKS_DEMO=1: offline quotes
};

}  // namespace stocks

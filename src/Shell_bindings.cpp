#include "Shell.hpp"
#include "Log.hpp"

#include <glibmm/main.h>
#include <glibmm/variant.h>
#include <gtkmm/eventcontrollerkey.h>

// Shell_bindings.cpp -- BINDINGS. What's wired to what: the win.* actions,
// the window's undo keys, the list's Delete key, the refresh timer. No slot
// bodies here: those are handlers.

namespace stocks {

void Shell::bind_actions() {  // bindings: win.* + undo keys + timer
    add_action("find", [this] { m_entry.grab_focus(); });
    add_action("refresh", sigc::mem_fun(*this, &Shell::on_refresh));
    m_act_remove = add_action("remove", sigc::mem_fun(*this, &Shell::on_remove));
    m_act_up     = add_action("move-up",   [this] { on_move(-1); });
    m_act_down   = add_action("move-down", [this] { on_move(+1); });
    m_act_undo   = add_action("undo", sigc::mem_fun(*this, &Shell::on_undo));
    m_act_redo   = add_action("redo", sigc::mem_fun(*this, &Shell::on_redo));
    add_action("about", sigc::mem_fun(*this, &Shell::on_about));
    add_action("shortcuts", sigc::mem_fun(*this, &Shell::on_shortcuts));
    add_action("dump-registry", sigc::mem_fun(*this, &Shell::on_dump_registry));
    add_action("quit", [this] { close(); });
    add_action_bool("points", sigc::mem_fun(*this, &Shell::on_toggle_pills), false);

    // win.range('1D') ... one parameterised verb for every range button and key.
    add_action_with_parameter("range", Glib::Variant<Glib::ustring>::variant_type(),
        [this](const Glib::VariantBase& v) {
            on_range(Glib::VariantBase::cast_dynamic<Glib::Variant<Glib::ustring>>(v).get());
        });

    // The model <-> journal <-> UI wiring. The store asks the journal whether
    // the door is open (the one-door guard); the journal reads the selection
    // and tells the UI when Undo / Redo change; a change repaints and saves.
    m_watch.set_door([this] { return m_journal.open(); });
    m_watch.set_on_change([this] { queue_repaint_list(); });
    m_journal.set_selection_source([this] {
        return m_sel.empty() ? std::vector<std::string>{} : std::vector<std::string>{m_sel};
    });
    m_journal.set_on_change([this] {
        update_undo_ui();
        save();
    });

    // Ctrl+Z from ANYWHERE but a text box (Cairn's undo stone): not an
    // accelerator, which would take Ctrl+Z from the symbol box. The window
    // hears it in the BUBBLE phase, only keys nothing else took.
    auto keys = Gtk::EventControllerKey::create();
    keys->signal_key_pressed().connect(
        [this](guint keyval, guint, Gdk::ModifierType state) {
            const auto mods = state & (Gdk::ModifierType::CONTROL_MASK | Gdk::ModifierType::SHIFT_MASK |
                                       Gdk::ModifierType::ALT_MASK);
            const auto CTRL = Gdk::ModifierType::CONTROL_MASK;
            const auto SHIFT = Gdk::ModifierType::SHIFT_MASK;
            const char* act = nullptr;
            if ((keyval == GDK_KEY_z || keyval == GDK_KEY_Z) && mods == CTRL)               act = "win.undo";
            else if ((keyval == GDK_KEY_z || keyval == GDK_KEY_Z) && mods == (CTRL | SHIFT)) act = "win.redo";
            else if ((keyval == GDK_KEY_y || keyval == GDK_KEY_Y) && mods == CTRL)          act = "win.redo";
            if (!act || focus_is_text()) return false;
            activate_action(act);
            return true;
        }, false);
    add_controller(keys);

    // Delete belongs to the LIST, so the symbol box keeps its own Delete.
    auto list_keys = Gtk::EventControllerKey::create();
    list_keys->signal_key_pressed().connect(
        [this](guint keyval, guint, Gdk::ModifierType state) {
            const auto mods = state & (Gdk::ModifierType::CONTROL_MASK | Gdk::ModifierType::SHIFT_MASK |
                                       Gdk::ModifierType::ALT_MASK);
            if ((keyval == GDK_KEY_Delete || keyval == GDK_KEY_KP_Delete || keyval == GDK_KEY_BackSpace) &&
                mods == Gdk::ModifierType{}) {
                on_remove();
                return true;
            }
            return false;
        }, false);
    m_list.add_controller(list_keys);

    // Quotes go stale: every minute, while the window lives.
    m_timer = Glib::signal_timeout().connect_seconds(
        [this] {
            refresh_all();
            return true;
        },
        60);
}

}  // namespace stocks

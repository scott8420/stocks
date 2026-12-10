#pragma once
#include "QuoteService.hpp"
#include "model/Quote.hpp"
#include "model/Watchlist.hpp"
#include "widgets/Widgets.hpp"

#include <giomm/menu.h>
#include <giomm/simpleaction.h>
#include <gtkmm/applicationwindow.h>
#include <sigc++/connection.h>

#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

// -----------------------------------------------------------------------------
// Shell -- the Stocks window, split across TUs by CATEGORY (Cairn's split
// class). This header is the index: every method's trailing tag names the
// file its body lives in.
//
//   Zones    -- construction: the frame, the sidebar, the detail side, the menu.
//               src/Shell_zones.cpp
//   Bindings -- actions, the window's undo keys, the timer.   src/Shell_bindings.cpp
//   Handlers -- on_*: what a user action does.               src/Shell_handlers.cpp
//   Helpers  -- fetching, painting, saving.                  src/Shell_helpers.cpp
//   Glue     -- the ctor + build_ui().                       src/Shell.cpp
//
// Finding things
//   "Where is the watchlist row built?"      -> Shell_helpers.cpp (make_row)
//   "Where does a quote land?"               -> Shell_helpers.cpp (refresh_all / on_day)
//   "What does typing a symbol + Enter do?"  -> Shell_handlers.cpp (on_entry_activate)
//   "Where does Ctrl+Z go?"                  -> Shell_bindings.cpp + Shell_handlers.cpp (on_undo)
//   "Where is the chart fed?"                -> Shell_helpers.cpp (load_range / paint_detail)
//
// The model (model/) knows no GTK. Every change to the watchlist goes through
// model::watch:: verbs, which go through the journal: the one door.
// -----------------------------------------------------------------------------
namespace stocks {

class AboutWindow;
class ShortcutsDialog;
class Chart;
class Sparkline;
class Ticker;
class PreferencesDialog;

class Shell : public Gtk::ApplicationWindow {
public:
    explicit Shell(bool demo);
    ~Shell() override;

    void build_ui();                               // category: glue

private:
    // -- zones ------------------------------------------------------------------
    void build_shell();                            // category: zone: frame + header + body
    void build_sidebar();                          // category: zone: brand, entry, list, foot
    void build_detail();                           // category: zone: empty page + quote page
    Glib::RefPtr<Gio::Menu> build_menu();          // category: zone: the hamburger model

    // -- bindings ---------------------------------------------------------------
    void bind_actions();                           // category: bindings: win.* + undo keys + timer

    // -- handlers ---------------------------------------------------------------
    void on_entry_activate();                      // category: handler: Enter in the symbol box
    void on_row_selected(Gtk::ListBoxRow* row);    // category: handler: the list's selection
    void on_remove();                              // category: handler: Delete / the minus button
    void on_move(int dir);                         // category: handler: Alt+Up / Alt+Down / the arrows
    void on_undo();                                // category: handler: Ctrl+Z / menu
    void on_redo();                                // category: handler: Ctrl+Shift+Z, Ctrl+Y / menu
    void on_range(const std::string& label);       // category: handler: a range button / Ctrl+1..7
    void on_toggle_pills();                        // category: handler: click a pill: % <-> points
    void on_refresh();                             // category: handler: Ctrl+R / F5 / the button
    void on_about();                               // category: handler
    void on_shortcuts();                           // category: handler
    void on_dump_registry();                       // category: handler
    void on_preferences();                         // category: handler: Ctrl+comma / menu
    void on_add_viewed();                          // category: handler: "Add to Watchlist" on a market

    // -- helpers ----------------------------------------------------------------
    void refresh_all();                            // category: helper: every row's + ticker's 1D quote
    void fetch_day(const std::string& sym);        // category: helper: one 1D quote -> on_day
    void paint_ticker();                           // category: helper: the strip from m_day
    void restart_timer();                          // category: helper: m_refresh_secs -> the timer
    void on_day(const std::string& sym, std::optional<model::Series> s, const std::string& err);   // helper
    void select(const std::string& sym);           // category: helper: the list + the detail follow
    void load_range();                             // category: helper: the chart's series for m_sel
    void paint_detail();                           // category: helper: header, chart, stats from the caches
    void paint_row(const std::string& sym);        // category: helper: one row's price, pill, sparkline
    void queue_repaint_list();                     // category: helper: one rebuild per idle
    void repaint_list();                           // category: helper: rows from the model, in order
    Gtk::Widget* make_row(const std::string& sym); // category: helper
    void update_undo_ui();                         // category: helper: labels + grey
    void update_mood();                            // category: helper: window tint from the selection
    void update_status();                          // category: helper: "Updated 3:41 PM"
    void save();                                   // category: helper: the watchlist file
    void show_entry_error(const std::string& msg); // category: helper
    bool focus_is_text() const;                    // category: helper: the symbol box has the keys

    // -- state ------------------------------------------------------------------
    // Declaration order matters: the store before the journal that holds it.
    model::Watchlist     m_watch;
    model::WatchJournal  m_journal{m_watch};
    std::string          m_sel;                    // the selected symbol ("" = none)
    model::Range         m_range = model::Range::D1;
    bool                 m_points = false;         // pills show points, not %
    std::string          m_saved_path;
    std::string          m_snapshot_path;          // the tile reads it (model/Snapshot)
    bool                 m_repaint_queued = false;
    bool                 m_painting = false;       // a repaint selects rows: not a user choice
    std::string          m_adding;                 // a symbol being checked before it is added

    std::map<std::string, model::Series> m_day;    // 1D quote per symbol (the rows)
    std::map<std::string, std::string>   m_errors; // last fetch error per symbol
    std::optional<model::Series>         m_series; // the chart's series for m_sel + m_range
    std::string                          m_series_key;   // "SYM|1D"
    long long                            m_updated = 0;  // last successful refresh (epoch s)
    int                                  m_inflight = 0;

    // Preferences (saved with the watchlist; applied live; not undoable).
    int                      m_refresh_secs = 60;   // 0 = off
    bool                     m_show_ticker = true;
    bool                     m_ticker_scroll = true;
    std::vector<std::string> m_ticker_syms;        // market symbols, catalog order

    QuoteService     m_quotes;
    sigc::connection m_timer;

    // -- widgets ----------------------------------------------------------------
    widgets::Button     m_about_button;    // the app's symbolic icon: opens About
    widgets::MenuButton m_menu_button;
    widgets::Box        m_root;            // ticker strip / body
    widgets::Box        m_ticker_strip;
    std::unique_ptr<Ticker> m_ticker;
    widgets::Box        m_body;            // sidebar | detail

    widgets::Box            m_sidebar;
    widgets::Label          m_brand, m_brand_date;
    widgets::Entry          m_entry;
    widgets::Label          m_entry_error;
    widgets::ScrolledWindow m_list_scroll;
    widgets::ListBox        m_list;
    widgets::Box            m_foot;
    widgets::Button         m_remove_button, m_up_button, m_down_button;
    widgets::Label          m_status;

    widgets::Stack          m_detail_stack;   // "empty" | "quote"
    widgets::Box            m_empty_page;
    widgets::ScrolledWindow m_quote_scroll;
    widgets::Box            m_quote_page;
    widgets::Label          m_d_symbol, m_d_name, m_d_price, m_d_change, m_d_asof;
    widgets::Button         m_d_add;          // shown for a market that isn't in the list
    widgets::Box            m_range_bar;
    std::vector<widgets::ToggleButton*> m_range_buttons;   // managed, owned by m_range_bar
    widgets::Label          m_chart_caption;
    widgets::Box            m_chart_card;
    std::unique_ptr<Chart>  m_chart;
    widgets::Grid           m_stats;
    std::map<std::string, Gtk::Label*> m_stat_values;      // managed, owned by m_stats

    struct RowParts {
        Gtk::Label*  price = nullptr;
        Gtk::Label*  name  = nullptr;
        Gtk::Button* pill  = nullptr;
        Sparkline*   spark = nullptr;
    };
    std::map<std::string, RowParts> m_rows;   // rebuilt with the list

    Glib::RefPtr<Gio::Menu>         m_edit_menu;
    Glib::RefPtr<Gio::SimpleAction> m_act_undo, m_act_redo, m_act_remove, m_act_up, m_act_down;

    std::unique_ptr<AboutWindow>     m_about;
    std::unique_ptr<ShortcutsDialog> m_shortcuts;
    std::unique_ptr<PreferencesDialog> m_prefs;
};

}  // namespace stocks

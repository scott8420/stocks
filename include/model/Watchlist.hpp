#pragma once
// model/Watchlist -- the symbols the user follows, in their order. GTK-free.
//
// The app's one store, and it meets the undo journal's contract (Cairn's undo
// stone, docs/undo.md): get / put by id (the symbol), by value. The PLACE is
// in the value (`pos`), so putting an old value back puts the symbol back in
// its old slot -- remove + undo lands where it was.
//
// Every user choice that changes the list (add, remove, move) is a verb in
// `watch::` that goes through Journal::run -- the one door -- and is listed in
// verbs(), which the selftest walks. put() counts any write with the door
// shut (strays()); loading the saved list is the one honest exception and says
// so with a `Loading` scope.
//
// Persistence is JSON: the symbols in order plus the preferences (the chart
// range, % or points, the refresh interval, the ticker and its markets). The
// preferences are not undoable -- they choose how to look and when to fetch,
// not what is kept; Preferences applies them live and they are easy to set back.
#include "model/Undo.hpp"

#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace stocks::model {

struct Watch {
    double pos = 0;   // the place in the list (sorts ascending)
    bool operator==(const Watch&) const = default;
};

class Watchlist {
public:
    using Id    = std::string;   // the symbol, normalised ("AAPL", "^GSPC")
    using Value = Watch;

    // -- the journal's contract ----------------------------------------------
    std::optional<Watch> get(const Id& id) const;
    void put(const Id& id, const std::optional<Watch>& v);

    // -- reading ---------------------------------------------------------------
    std::vector<Id> symbols() const;              // in list order
    std::size_t     count() const { return m_items.size(); }
    bool            contains(const Id& id) const { return m_items.count(id) > 0; }
    double          pos_end() const;              // a place after the last

    // -- the one-door guard ----------------------------------------------------
    void set_door(std::function<bool()> open) { m_door = std::move(open); }
    int  strays() const { return m_strays; }
    struct Loading {
        explicit Loading(Watchlist& w) : m_w(w) { ++m_w.m_loading; }
        ~Loading() { --m_w.m_loading; }
        Watchlist& m_w;
    };
    void set_on_change(std::function<void()> f) { m_changed = std::move(f); }

private:
    std::map<Id, Watch>   m_items;
    int                   m_strays = 0;
    int                   m_loading = 0;
    std::function<bool()> m_door;
    std::function<void()> m_changed;
};

using WatchJournal = Journal<Watchlist>;

// -- the verbs: every user choice that changes the list ------------------------
namespace watch {
bool add(WatchJournal& j, Watchlist& w, const std::string& symbol);
bool remove(WatchJournal& j, Watchlist& w, const std::string& symbol);
bool move_up(WatchJournal& j, Watchlist& w, const std::string& symbol);
bool move_down(WatchJournal& j, Watchlist& w, const std::string& symbol);

// The verb table the selftest walks: name + a call on a list that holds at
// least two symbols, the first of which is `first`.
struct Verb {
    const char* name;
    std::function<bool(WatchJournal&, Watchlist&, const std::string& first)> run;
};
const std::vector<Verb>& verbs();
}  // namespace watch

// The symbols a first run starts with. (The big indexes ride in the ticker.)
const std::vector<std::string>& default_symbols();

// -- the markets the ticker can show -------------------------------------------
struct Market {
    const char* symbol;   // "^DJI"
    const char* label;    // "Dow" -- what the ticker says
    const char* name;     // "Dow Jones Industrial Average" -- the prefs row
};
const std::vector<Market>& markets();          // catalog order = ticker order
const Market* find_market(std::string_view symbol);

// -- auto-refresh ----------------------------------------------------------------
// The intervals Preferences offers, in seconds; 0 = off.
const std::vector<int>& refresh_choices();
std::string refresh_label(int secs);           // "Every minute", "Off"
int         snap_refresh(int secs);            // the nearest offered choice

// -- persistence ---------------------------------------------------------------
struct Saved {
    Saved();                                        // ticker = every market
    std::vector<std::string> symbols;
    std::string              range = "1D";   // a RangeSpec label
    bool                     show_points = false;   // pills: false = %, true = points
    int                      refresh_secs = 60;     // one of refresh_choices(); 0 = off
    bool                     show_ticker = true;
    bool                     ticker_scroll = true;  // a moving marquee; off = still
    std::vector<std::string> ticker;                // market symbols, catalog order
    bool                     fresh = true;   // nothing was on disk (or it was unreadable)
};
std::string to_json(const Saved& s);
Saved       from_json(std::string_view text);   // tolerant: bad entries dropped
Saved       load_saved(const std::string& path);
bool        save_saved(const std::string& path, const Saved& s);   // tmp + rename

}  // namespace stocks::model

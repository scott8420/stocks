#pragma once
// model/Snapshot -- what the quick-settings tile reads. GTK-free.
//
// The tile runs inside GNOME Shell and does no fetching of its own: Stocks
// writes the ticker's markets to a small JSON file every time it paints the
// ticker (~/.cache/stocks/ticker.json), and the tile watches that file. So the
// tile and the window always say the same numbers, and when Stocks is closed
// the tile shows the last ones it wrote, with their age.
//
// The shape (version 1) is the contract with the tile's lib.js
// (parseSnapshot); change one, change the other. tools/test_tile_lib.mjs
// parses a file this code wrote in the selftest.
#include <string>
#include <vector>

namespace stocks::model {

struct SnapItem {
    std::string symbol;   // "^DJI"
    std::string label;    // "Dow"
    std::string price;    // "44,789.90" -- already formatted, so both sides agree
    std::string change;   // "+0.42%" or "+187.20", as the pills show it
    int         dir = 0;  // -1 / 0 / +1
};

struct Snapshot {
    long long             updated = 0;   // epoch s of the newest quote in it (0 = none yet)
    bool                  demo = false;
    std::vector<SnapItem> items;         // the ticker's order
};

std::string snapshot_json(const Snapshot& s);
bool        write_snapshot(const std::string& path, const Snapshot& s);   // tmp + rename

}  // namespace stocks::model

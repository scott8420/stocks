#include "model/Watchlist.hpp"
#include "model/Quote.hpp"

#include <json.hpp>

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>

// model/Watchlist.cpp -- the store, its verbs, the JSON file. No GTK.

namespace stocks::model {

using nlohmann::json;

std::optional<Watch> Watchlist::get(const Id& id) const {
    auto it = m_items.find(id);
    if (it == m_items.end()) return std::nullopt;
    return it->second;
}

void Watchlist::put(const Id& id, const std::optional<Watch>& v) {
    if (m_loading == 0 && (!m_door || !m_door())) ++m_strays;
    if (v) m_items[id] = *v;
    else   m_items.erase(id);
    if (m_changed) m_changed();
}

std::vector<Watchlist::Id> Watchlist::symbols() const {
    std::vector<std::pair<double, Id>> v;
    v.reserve(m_items.size());
    for (const auto& [id, w] : m_items) v.emplace_back(w.pos, id);
    std::sort(v.begin(), v.end());
    std::vector<Id> out;
    out.reserve(v.size());
    for (auto& p : v) out.push_back(std::move(p.second));
    return out;
}

double Watchlist::pos_end() const {
    double hi = 0;
    for (const auto& [id, w] : m_items) hi = std::max(hi, w.pos);
    return hi + 1;
}

namespace watch {

namespace {
// Swap places with the neighbour `dir` away (-1 up, +1 down). One step, two ids.
bool swap_with(WatchJournal& j, Watchlist& w, const std::string& sym, int dir, const char* verb) {
    const auto syms = w.symbols();
    auto it = std::find(syms.begin(), syms.end(), sym);
    if (it == syms.end()) return false;
    const auto i = static_cast<long>(it - syms.begin());
    const long k = i + dir;
    if (k < 0 || k >= static_cast<long>(syms.size())) return false;
    const std::string other = syms[static_cast<std::size_t>(k)];
    return j.run(std::string(verb) + " “" + sym + "”", {sym, other},
                 [&w, &sym, &other]() {
                     auto a = w.get(sym);
                     auto b = w.get(other);
                     std::swap(a->pos, b->pos);
                     w.put(sym, a);
                     w.put(other, b);
                 });
}
}  // namespace

bool add(WatchJournal& j, Watchlist& w, const std::string& symbol) {
    auto s = normalize_symbol(symbol);
    if (!s || w.contains(*s)) return false;
    const double pos = w.pos_end();
    return j.run("Add “" + *s + "”", {*s},
                 [&w, &s, pos]() { w.put(*s, Watch{pos}); });
}

bool remove(WatchJournal& j, Watchlist& w, const std::string& symbol) {
    if (!w.contains(symbol)) return false;
    return j.run("Remove “" + symbol + "”", {symbol},
                 [&w, &symbol]() { w.put(symbol, std::nullopt); });
}

bool move_up(WatchJournal& j, Watchlist& w, const std::string& s)   { return swap_with(j, w, s, -1, "Move up"); }
bool move_down(WatchJournal& j, Watchlist& w, const std::string& s) { return swap_with(j, w, s, +1, "Move down"); }

const std::vector<Verb>& verbs() {
    static const std::vector<Verb> v = {
        {"add",       [](WatchJournal& j, Watchlist& w, const std::string&) { return add(j, w, "ZZTEST"); }},
        {"remove",    [](WatchJournal& j, Watchlist& w, const std::string& f) { return remove(j, w, f); }},
        {"move_down", [](WatchJournal& j, Watchlist& w, const std::string& f) { return move_down(j, w, f); }},
        {"move_up",   [](WatchJournal& j, Watchlist& w, const std::string& f) {
             // `first` is at the top; move the second one up instead.
             auto syms = w.symbols();
             return syms.size() > 1 && syms[0] == f ? move_up(j, w, syms[1]) : move_up(j, w, f);
         }},
    };
    return v;
}

}  // namespace watch

const std::vector<std::string>& default_symbols() {
    static const std::vector<std::string> d = {
        "AAPL", "MSFT", "NVDA", "GOOGL", "AMZN", "TSLA", "META", "BTC-USD",
    };
    return d;
}

const std::vector<Market>& markets() {
    static const std::vector<Market> m = {
        {"^DJI",  "Dow",          "Dow Jones Industrial Average"},
        {"^IXIC", "Nasdaq",       "Nasdaq Composite"},
        {"^GSPC", "S&P 500",      "S&P 500"},
        {"^RUT",  "Russell 2000", "Russell 2000"},
    };
    return m;
}

const Market* find_market(std::string_view symbol) {
    for (const auto& m : markets())
        if (symbol == m.symbol) return &m;
    return nullptr;
}

const std::vector<int>& refresh_choices() {
    static const std::vector<int> c = {0, 15, 30, 60, 120, 300, 900};
    return c;
}

std::string refresh_label(int secs) {
    if (secs <= 0) return "Off";
    if (secs < 60) return "Every " + std::to_string(secs) + " seconds";
    if (secs == 60) return "Every minute";
    return "Every " + std::to_string(secs / 60) + " minutes";
}

int snap_refresh(int secs) {
    if (secs <= 0) return 0;
    int best = refresh_choices()[1];
    for (int c : refresh_choices())
        if (c > 0 && std::abs(c - secs) < std::abs(best - secs)) best = c;
    return best;
}

std::string to_json(const Saved& s) {
    json j;
    j["version"] = 1;
    j["symbols"] = s.symbols;
    j["range"] = s.range;
    j["show_points"] = s.show_points;
    j["refresh_secs"] = s.refresh_secs;
    j["show_ticker"] = s.show_ticker;
    j["ticker_scroll"] = s.ticker_scroll;
    j["ticker"] = s.ticker;
    return j.dump(2) + "\n";
}

namespace {
std::vector<std::string> all_markets() {
    std::vector<std::string> v;
    for (const auto& m : markets()) v.push_back(m.symbol);
    return v;
}
}  // namespace

Saved::Saved() : ticker(all_markets()) {}

Saved from_json(std::string_view text) {
    Saved out;
    json j = json::parse(text.begin(), text.end(), nullptr, false);
    if (j.is_discarded() || !j.is_object()) return out;   // fresh = true
    out.fresh = false;
    std::set<std::string> seen;
    if (auto it = j.find("symbols"); it != j.end() && it->is_array())
        for (const auto& e : *it)
            if (e.is_string())
                if (auto s = normalize_symbol(e.get<std::string>()); s && seen.insert(*s).second)
                    out.symbols.push_back(*s);
    if (auto it = j.find("range"); it != j.end() && it->is_string())
        if (range_from_label(it->get<std::string>())) out.range = it->get<std::string>();
    if (auto it = j.find("show_points"); it != j.end() && it->is_boolean())
        out.show_points = it->get<bool>();
    if (auto it = j.find("refresh_secs"); it != j.end() && it->is_number_integer())
        out.refresh_secs = snap_refresh(it->get<int>());
    if (auto it = j.find("show_ticker"); it != j.end() && it->is_boolean())
        out.show_ticker = it->get<bool>();
    if (auto it = j.find("ticker_scroll"); it != j.end() && it->is_boolean())
        out.ticker_scroll = it->get<bool>();
    if (auto it = j.find("ticker"); it != j.end() && it->is_array()) {
        // Keep catalog order and only known markets, whatever the file says.
        std::set<std::string> want;
        for (const auto& e : *it)
            if (e.is_string()) want.insert(e.get<std::string>());
        out.ticker.clear();
        for (const auto& m : markets())
            if (want.count(m.symbol)) out.ticker.push_back(m.symbol);
    }
    return out;
}

Saved load_saved(const std::string& path) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return Saved{};
    std::stringstream ss;
    ss << f.rdbuf();
    return from_json(ss.str());
}

bool save_saved(const std::string& path, const Saved& s) {
    namespace fs = std::filesystem;
    std::error_code ec;
    fs::create_directories(fs::path(path).parent_path(), ec);
    const std::string tmp = path + ".tmp";
    {
        std::ofstream f(tmp, std::ios::binary | std::ios::trunc);
        if (!f) return false;
        f << to_json(s);
        if (!f) return false;
    }
    fs::rename(tmp, path, ec);
    return !ec;
}

}  // namespace stocks::model

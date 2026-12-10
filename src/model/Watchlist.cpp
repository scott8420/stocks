#include "model/Watchlist.hpp"
#include "model/Quote.hpp"

#include <json.hpp>

#include <algorithm>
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
        "^GSPC", "^IXIC", "^DJI", "AAPL", "MSFT", "NVDA", "GOOGL", "AMZN", "TSLA", "BTC-USD",
    };
    return d;
}

std::string to_json(const Saved& s) {
    json j;
    j["version"] = 1;
    j["symbols"] = s.symbols;
    j["range"] = s.range;
    j["show_points"] = s.show_points;
    return j.dump(2) + "\n";
}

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

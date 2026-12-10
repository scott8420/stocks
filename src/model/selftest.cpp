// stocks_selftest -- the headless model harness. No display, no network.
//
//   ./build/stocks_selftest
//
// Exercises everything GTK-free: the Yahoo parser on a fixture of the real
// response shape (nulls and all), the URL, symbol rules, every string the UI
// formats, the watchlist verbs through the undo journal (the one-door gate),
// the saved file, the demo feed through the real parser, the stylesheet
// agreeing with model/Look, and the shortcut registry.

#include "model/Demo.hpp"
#include "model/Format.hpp"
#include "model/Look.hpp"
#include "model/Quote.hpp"
#include "model/Shortcuts.hpp"
#include "model/Snapshot.hpp"
#include "model/Watchlist.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace model = stocks::model;

namespace {
int g_pass = 0, g_fail = 0;
void check(const std::string& name, bool ok, const std::string& detail = "") {
    if (ok) { ++g_pass; std::cout << "  PASS  " << name; }
    else    { ++g_fail; std::cout << "  FAIL  " << name; }
    if (!detail.empty()) std::cout << "  (" << detail << ")";
    std::cout << "\n";
}
bool near(double a, double b, double eps = 1e-9) { return std::fabs(a - b) <= eps; }

// The shape Yahoo's v8 chart endpoint returns (trimmed): meta, timestamps,
// indicators.quote[0] with a null in the middle.
const char* kFixture = R"({"chart":{"result":[{"meta":{
  "currency":"USD","symbol":"AAPL","exchangeName":"NMS","fullExchangeName":"NasdaqGS",
  "instrumentType":"EQUITY","firstTradeDate":345479400,"regularMarketTime":1765400400,
  "hasPrePostMarketData":true,"gmtoffset":-18000,"timezone":"EST",
  "exchangeTimezoneName":"America/New_York","regularMarketPrice":243.85,
  "fiftyTwoWeekHigh":260.1,"fiftyTwoWeekLow":164.08,"regularMarketDayHigh":244.0,
  "regularMarketDayLow":240.5,"regularMarketVolume":41875000,
  "longName":"Apple Inc.","shortName":"Apple Inc.","chartPreviousClose":241.0,
  "previousClose":241.0,"scale":3,"priceHint":2,"dataGranularity":"5m","range":"1d"},
  "timestamp":[1765377000,1765377300,1765377600,1765377900],
  "indicators":{"quote":[{"close":[241.5,null,242.75,243.85],
  "open":[null,241.6,241.9,242.8],"high":[241.9,null,243,244],
  "low":[240.5,null,241.8,242.7],"volume":[100,null,200,300]}]}}],"error":null}})";

const char* kNotFound =
    R"({"chart":{"result":null,"error":{"code":"Not Found","description":"No data found, symbol may be delisted"}}})";

std::string read_file(const std::string& p) {
    std::ifstream f(p, std::ios::binary);
    std::stringstream ss;
    ss << f.rdbuf();
    return ss.str();
}

struct Fixture {
    model::Watchlist    w;
    model::WatchJournal j{w};
    explicit Fixture(std::vector<std::string> syms = {"AAPL", "MSFT", "NVDA"}) {
        w.set_door([this] { return j.open(); });
        model::Watchlist::Loading load(w);
        double pos = 1;
        for (auto& s : syms) w.put(s, model::Watch{pos++});
    }
};

std::string join(const std::vector<std::string>& v) {
    std::string o;
    for (auto& s : v) o += (o.empty() ? "" : ",") + s;
    return o;
}

}  // namespace

int main() {
    std::cout << "stocks_selftest\n\nquote: the parser\n";
    {
        std::string err;
        auto s = model::parse_chart(kFixture, &err);
        check("quote: fixture parses", s.has_value(), err);
        if (s) {
            check("quote: symbol / name / exchange", s->symbol == "AAPL" && s->name == "Apple Inc." &&
                                                     s->exchange == "NasdaqGS");
            check("quote: price + prev close", near(s->price, 243.85) && near(s->prev_close, 241.0));
            check("quote: change", near(s->change(), 2.85, 1e-9), std::to_string(s->change()));
            check("quote: change %", near(s->change_pct(), 2.85 / 241.0 * 100, 1e-9));
            check("quote: null close drops its time", s->t.size() == 3 && s->c.size() == 3 &&
                                                       s->t[1] == 1765377600);
            check("quote: open = first non-null", near(s->open, 241.6));
            check("quote: 52w + volume", near(s->wk52_high, 260.1) && near(s->volume, 41875000));
            check("quote: gmtoffset + tz", s->gmtoffset == -18000 && s->tz == "EST");
            check("quote: range change", near(s->range_change(), 243.85 - 241.5));
        }
        err.clear();
        check("quote: Yahoo's 'not found' is an error with its words",
              !model::parse_chart(kNotFound, &err) && err.find("No data found") != std::string::npos, err);
        check("quote: garbage is refused", !model::parse_chart("<html>", &err));
        check("quote: empty result is refused", !model::parse_chart(R"({"chart":{"result":[]}})"));
        check("quote: no price + no series is refused",
              !model::parse_chart(R"({"chart":{"result":[{"meta":{"symbol":"X"}}]}})"));
        auto np = model::parse_chart(
            R"({"chart":{"result":[{"meta":{"symbol":"X"},"timestamp":[1,2],"indicators":{"quote":[{"close":[1.5,2.5]}]}}]}})");
        check("quote: no price -> last close", np && near(np->price, 2.5));
    }

    std::cout << "\nquote: url, ranges, symbols\n";
    {
        const auto u = model::chart_url("^GSPC", model::Range::M6);
        check("url: caret encoded", u.find("/chart/%5EGSPC?") != std::string::npos, u);
        check("url: range + interval", u.find("range=6mo&interval=1d") != std::string::npos, u);
        check("url: BTC-USD stays", model::chart_url("BTC-USD", model::Range::D1).find("/BTC-USD?") != std::string::npos);
        check("ranges: seven, labels unique", model::ranges().size() == 7);
        bool round = true;
        for (const auto& r : model::ranges()) round = round && model::range_from_label(r.label) == r.range;
        check("ranges: label round-trips", round);
        check("ranges: unknown label", !model::range_from_label("2W"));
        check("symbol: trims + uppercases", model::normalize_symbol("  aapl ") == std::optional<std::string>("AAPL"));
        check("symbol: index / crypto / fx", model::normalize_symbol("^gspc") && model::normalize_symbol("btc-usd") &&
                                             model::normalize_symbol("EURUSD=X") && model::normalize_symbol("BRK.B"));
        check("symbol: refuses spaces inside", !model::normalize_symbol("AA PL"));
        check("symbol: refuses empty", !model::normalize_symbol("   "));
        check("symbol: refuses junk", !model::normalize_symbol("AAPL;rm"));
        check("symbol: refuses > 20", !model::normalize_symbol(std::string(21, 'A')));
    }

    std::cout << "\nformat\n";
    {
        auto eq = [](const std::string& name, const std::string& got, const std::string& want) {
            check(name, got == want, "got '" + got + "', want '" + want + "'");
        };
        eq("price: grouping", model::fmt_price(1234.5), "1,234.50");
        eq("price: big", model::fmt_price(97123.456), "97,123.46");
        eq("price: millions", model::fmt_price(1234567.0), "1,234,567.00");
        eq("price: under 1", model::fmt_price(0.12345), "0.1235");
        eq("price: small", model::fmt_price(12.0), "12.00");
        eq("price: NaN", model::fmt_price(model::kNaN), "\u2014");
        eq("change: up", model::fmt_change(1.234), "+1.23");
        eq("change: down", model::fmt_change(-1234.5), "-1,234.50");
        eq("change: zero", model::fmt_change(0), "+0.00");
        eq("pct: up", model::fmt_pct(0.5432), "+0.54%");
        eq("pct: down", model::fmt_pct(-12.0), "-12.00%");
        eq("compact: M", model::fmt_compact(41875000), "41.88M");
        eq("compact: B", model::fmt_compact(1.2e9), "1.20B");
        eq("compact: T", model::fmt_compact(3.4e12), "3.40T");
        eq("compact: K", model::fmt_compact(5300), "5.30K");
        eq("compact: small", model::fmt_compact(999), "999");
        check("direction", model::direction(1) == 1 && model::direction(-0.1) == -1 &&
                           model::direction(0) == 0 && model::direction(model::kNaN) == 0);
        // 1765400400 = 2025-12-10 21:00 UTC = 4:00 PM EST.
        eq("clock: EST", model::fmt_clock(1765400400, -18000), "4:00 PM");
        eq("clock: midnight", model::fmt_clock(1765324800, 0), "12:00 AM");
        eq("day", model::fmt_day(1765400400, -18000), "Dec 10");
        eq("day year", model::fmt_day_year(1765400400, -18000), "Dec 10, 2025");
        eq("month year", model::fmt_month_year(1765400400, -18000), "Dec 2025");
        eq("long date", model::fmt_long_date(1765400400, -18000), "December 10");
        auto t = model::nice_ticks(240.5, 244.0, 4);
        check("ticks: round steps inside", !t.empty() && t.front() >= 240.5 && t.back() <= 244.0 &&
                                           near(t[1] - t[0], 1.0), std::to_string(t.size()));
        auto t2 = model::nice_ticks(0.0012, 0.0019, 4);
        check("ticks: tiny ranges", t2.size() >= 3);
        check("ticks: flat", model::nice_ticks(5, 5).size() == 1);
    }

    std::cout << "\nwatchlist: verbs through the journal\n";
    {
        Fixture f;
        check("load: three, in order", join(f.w.symbols()) == "AAPL,MSFT,NVDA");
        check("load: not a step", !f.j.can_undo());
        check("add", model::watch::add(f.j, f.w, " tsla") && join(f.w.symbols()) == "AAPL,MSFT,NVDA,TSLA");
        check("add: label", f.j.undo_label() == "Add “TSLA”", f.j.undo_label());
        check("add: duplicate refused, no step", !model::watch::add(f.j, f.w, "AAPL") &&
                                                 f.j.undo_label() == "Add “TSLA”");
        check("add: bad symbol refused", !model::watch::add(f.j, f.w, "no way"));
        check("remove", model::watch::remove(f.j, f.w, "MSFT") && join(f.w.symbols()) == "AAPL,NVDA,TSLA");
        check("remove: undo puts it back in its slot",
              f.j.undo().done && join(f.w.symbols()) == "AAPL,MSFT,NVDA,TSLA");
        check("remove: redo", f.j.redo().done && join(f.w.symbols()) == "AAPL,NVDA,TSLA");
        check("move down", model::watch::move_down(f.j, f.w, "AAPL") && join(f.w.symbols()) == "NVDA,AAPL,TSLA");
        check("move down: last refused", !model::watch::move_down(f.j, f.w, "TSLA"));
        check("move up", model::watch::move_up(f.j, f.w, "TSLA") && join(f.w.symbols()) == "NVDA,TSLA,AAPL");
        check("move up: first refused", !model::watch::move_up(f.j, f.w, "NVDA"));
        check("move: one step each", f.j.undo().done && join(f.w.symbols()) == "NVDA,AAPL,TSLA");
        while (f.j.can_undo()) f.j.undo();
        check("undo all: back to the load", join(f.w.symbols()) == "AAPL,MSFT,NVDA");
        check("gate: no stray writes", f.w.strays() == 0, std::to_string(f.w.strays()));

        // The gate: every verb in the table writes only through the door, is
        // one step, and undoes to exactly what was there.
        for (const auto& v : model::watch::verbs()) {
            Fixture g;
            const auto before = g.w.symbols();
            const bool did = v.run(g.j, g.w, before.front());
            const auto after = g.w.symbols();
            g.j.undo();
            check(std::string("gate: ") + v.name + " changes, one door, undoes clean",
                  did && after != before && g.w.strays() == 0 && g.w.symbols() == before &&
                      !g.j.can_undo());
        }
        Fixture s;
        s.w.put("ROGUE", model::Watch{9});
        check("gate: a write outside the door is counted", s.w.strays() == 1);
    }

    std::cout << "\nwatchlist: the saved file\n";
    {
        model::Saved sv;
        sv.symbols = {"AAPL", "^GSPC", "BTC-USD"};
        sv.range = "6M";
        sv.show_points = true;
        sv.fresh = false;
        const auto back = model::from_json(model::to_json(sv));
        check("json: round trip", back.symbols == sv.symbols && back.range == "6M" && back.show_points && !back.fresh);
        const auto bad = model::from_json(R"({"symbols":["aapl","AAPL","bad sym",3,"msft"],"range":"9Q"})");
        check("json: tolerant (dups, junk, bad range)", join(bad.symbols) == "AAPL,MSFT" && bad.range == "1D");
        check("json: not json -> fresh", model::from_json("nope").fresh);
        const auto dir = std::filesystem::temp_directory_path() / "stocks_selftest";
        std::filesystem::remove_all(dir);
        const std::string path = (dir / "sub" / "watchlist.json").string();
        check("file: missing -> fresh", model::load_saved(path).fresh);
        check("file: save creates dirs", model::save_saved(path, sv));
        check("file: load", model::load_saved(path).symbols == sv.symbols);
        check("file: no tmp left", !std::filesystem::exists(path + ".tmp"));
        std::filesystem::remove_all(dir);
        check("defaults: eight, all valid", model::default_symbols().size() == 8 && [] {
            for (auto& s : model::default_symbols()) if (!model::normalize_symbol(s)) return false;
            return true;
        }());
    }

    std::cout << "\nprefs: markets, refresh, the ticker\n";
    {
        check("markets: Dow, Nasdaq, S&P 500, Russell 2000",
              model::markets().size() == 4 && std::string(model::markets()[0].symbol) == "^DJI" &&
                  std::string(model::markets()[3].symbol) == "^RUT");
        bool valid = true;
        for (const auto& m : model::markets()) valid = valid && model::normalize_symbol(m.symbol) == std::optional<std::string>(m.symbol);
        check("markets: symbols are normal", valid);
        check("markets: find", model::find_market("^RUT") && !model::find_market("AAPL"));
        check("refresh: labels", model::refresh_label(0) == "Off" && model::refresh_label(60) == "Every minute" &&
                                 model::refresh_label(30) == "Every 30 seconds" &&
                                 model::refresh_label(300) == "Every 5 minutes");
        check("refresh: snap", model::snap_refresh(0) == 0 && model::snap_refresh(-5) == 0 &&
                               model::snap_refresh(70) == 60 && model::snap_refresh(100000) == 900 &&
                               model::snap_refresh(1) == 15);
        model::Saved d;
        check("prefs: defaults (1 min, ticker on, every market)",
              d.refresh_secs == 60 && d.show_ticker && d.ticker.size() == 4);
        model::Saved p;
        p.refresh_secs = 300;
        p.show_ticker = false;
        p.ticker = {"^DJI", "^RUT"};
        p.ticker_scroll = false;
        auto b = model::from_json(model::to_json(p));
        check("prefs: round trip", b.refresh_secs == 300 && !b.show_ticker && !b.ticker_scroll &&
                                   join(b.ticker) == "^DJI,^RUT");
        auto o = model::from_json(R"({"symbols":[],"ticker":["^RUT","AAPL","^DJI"],"refresh_secs":7})");
        check("prefs: ticker keeps catalog order, drops non-markets", join(o.ticker) == "^DJI,^RUT");
        check("prefs: odd interval snaps", o.refresh_secs == 15);
        auto old = model::from_json(R"({"symbols":["AAPL"]})");
        check("prefs: an s001 file gets the defaults", old.refresh_secs == 60 && old.show_ticker && old.ticker_scroll &&
                                                           old.ticker.size() == 4);
        auto none = model::from_json(R"({"ticker":[]})");
        check("prefs: an empty ticker stays empty", none.ticker.empty());
    }

    std::cout << "\ndemo: through the real parser\n";
    {
        const long long now = 1765400400;
        bool all = true;
        double p1 = model::kNaN;
        for (const auto& r : model::ranges()) {
            auto s = model::parse_chart(model::demo_chart_json("AAPL", r.range, now));
            all = all && s && s->c.size() >= 20 && s->t.size() == s->c.size();
            if (s && r.range == model::Range::D1) p1 = s->price;
            if (s) all = all && near(s->c.back(), p1, 1e-6 * p1);
        }
        check("demo: every range parses and ends at today's price", all);
        check("demo: deterministic", model::demo_chart_json("NVDA", model::Range::M1, now) ==
                                     model::demo_chart_json("NVDA", model::Range::M1, now));
        auto u = model::parse_chart(model::demo_chart_json("ZZZZ", model::Range::D1, now));
        check("demo: any symbol works", u && u->symbol == "ZZZZ" && u->name == "ZZZZ Holdings");
        auto i = model::parse_chart(model::demo_chart_json("^GSPC", model::Range::D1, now));
        check("demo: known names", i && i->name == "S&P 500" && i->instrument == "INDEX");
        auto rut = model::parse_chart(model::demo_chart_json("^RUT", model::Range::D1, now));
        check("demo: Russell 2000", rut && rut->name == "Russell 2000");
    }

    std::cout << "\nlook: model and stylesheet agree\n";
    {
        const std::string css = read_file(std::string(STOCKS_SOURCE_DIR) + "/resources/look.css");
        check("css: found", !css.empty());
        auto ct = model::look::css_tints(css);
        bool same = ct.size() == model::look::tints().size();
        for (auto& t : model::look::tints()) same = same && std::find(ct.begin(), ct.end(), t) != ct.end();
        check("css: every tint has its window rule, none extra", same, join(ct));
        auto hues = model::look::css_hues(css);
        check("css: hue-0 .. hue-7", hues.size() == model::look::kHues && hues.front() == 0 &&
                                     hues.back() == model::look::kHues - 1);
        check("css: no double hyphen in a comment", !model::look::css_comment_has_double_hyphen(css));
        check("hue: stable + in range", model::look::hue_for("AAPL") == model::look::hue_for("AAPL") &&
                                        model::look::hue_for("MSFT") < model::look::kHues);
        check("tint_for", std::string(model::look::tint_for(1)) == "up" &&
                          std::string(model::look::tint_for(-1)) == "down" &&
                          std::string(model::look::tint_for(0)) == "flat");
    }

    std::cout << "\nsnapshot: the tile's file\n";
    {
        model::Snapshot s;
        s.updated = 1765400400;
        s.demo = true;
        s.items = {{"^DJI", "Dow", "44,789.90", "+0.42%", 1}, {"^RUT", "Russell 2000", "2,363.72", "-1.10%", -1}};
        const std::string j = model::snapshot_json(s);
        check("snapshot: version 1 + fields", j.find("\"version\": 1") != std::string::npos &&
                                              j.find("\"label\": \"Russell 2000\"") != std::string::npos &&
                                              j.find("\"dir\": -1") != std::string::npos);
        // Written where tools/test_tile_lib.mjs reads it (the JS side parses
        // exactly what this code wrote).
        const std::string out = std::string(STOCKS_BINARY_DIR) + "/tile-fixture.json";
        check("snapshot: written", model::write_snapshot(out, s) && !std::filesystem::exists(out + ".tmp"));
        check("snapshot: empty is valid", model::snapshot_json(model::Snapshot{}).find("\"items\": []") != std::string::npos);
    }

    std::cout << "\nshortcuts\n";
    {
        const auto col = model::find_accel_collisions();
        check("shortcuts: no collisions", col.empty(), col.empty() ? "" : col.front());
        bool sorted = true;
        const auto& reg = model::shortcut_registry();
        for (std::size_t i = 1; i < reg.size(); ++i) sorted = sorted && reg[i - 1].section <= reg[i].section;
        check("shortcuts: sections authored A-Z", sorted);
        check("shortcuts: format", model::format_accel("<Ctrl><Shift>z") == "Ctrl+Shift+Z" &&
                                   model::format_accel("<Alt>Up") == "Alt+↑");
    }

    std::cout << "\n" << g_pass << " pass / " << g_fail << " fail\n";
    return g_fail == 0 ? 0 : 1;
}

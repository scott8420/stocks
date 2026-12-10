#pragma once
// model/Quote -- what a quote IS, and how one arrives. GTK-free.
//
// The data source is Yahoo Finance's public chart endpoint (v8/finance/chart):
// one GET per symbol per range gives the meta block (price, previous close,
// day / 52-week range, volume, names, exchange) AND the series the chart and
// the sparkline draw. No key, no account. It is unofficial: if Yahoo changes
// it, parse_chart() is the one place that has to follow.
//
// The seam: the network half (QuoteService, GTK side) hands raw bytes to
// parse_chart(); demo mode hands it bytes from model/Demo. Both go through the
// SAME parser, so the fixture exercises the real path (CANON: fixture data
// through the real seam), and the selftest parses a captured-shape fixture.

#include <cmath>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace stocks::model {

enum class Range { D1, D5, M1, M6, YTD, Y1, Y5 };

struct RangeSpec {
    Range       range;
    const char* label;      // "1D" -- the button, the action target, the saved pref
    const char* yrange;     // Yahoo's range=
    const char* interval;   // Yahoo's interval=
};

const std::vector<RangeSpec>& ranges();
const RangeSpec& spec(Range r);
std::optional<Range> range_from_label(std::string_view label);

inline constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();

struct Series {
    std::string symbol;
    std::string name;          // longName, else shortName, else the symbol
    std::string currency;
    std::string exchange;      // fullExchangeName, else exchangeName
    std::string instrument;    // EQUITY, INDEX, CRYPTOCURRENCY, ETF ...
    double price      = kNaN;  // regularMarketPrice
    double prev_close = kNaN;  // previousClose (1D), else chartPreviousClose
    double open       = kNaN;  // first open of the series
    double day_high   = kNaN;
    double day_low    = kNaN;
    double wk52_high  = kNaN;
    double wk52_low   = kNaN;
    double volume     = kNaN;
    long long market_time = 0; // regularMarketTime (epoch s)
    int       gmtoffset   = 0; // seconds, the exchange's
    std::string tz;            // "EST"

    std::vector<long long> t;  // timestamps; null closes are dropped with their time
    std::vector<double>    c;  // closes

    // The day's move, from the previous close.
    double change() const { return price - prev_close; }
    double change_pct() const { return prev_close != 0 ? (price - prev_close) / prev_close * 100.0 : kNaN; }
    // The move across the series (the chart's colour for ranges past 1D).
    double range_change() const { return c.empty() ? kNaN : c.back() - c.front(); }
    double range_pct() const {
        return (c.empty() || c.front() == 0) ? kNaN : (c.back() - c.front()) / c.front() * 100.0;
    }
};

// Bytes -> a Series. nullopt + *err on anything unusable, including Yahoo's own
// {"chart":{"error":{"description":"No data found, symbol may be delisted"}}}.
std::optional<Series> parse_chart(std::string_view json, std::string* err = nullptr);

// The URL for a symbol and range. The symbol is percent-encoded (^GSPC).
std::string chart_url(const std::string& symbol, Range r, const std::string& host = "query1.finance.yahoo.com");

// "aapl " -> "AAPL". nullopt when it can't be a ticker: 1..20 of A-Z 0-9 . ^ = - .
std::optional<std::string> normalize_symbol(std::string_view raw);

}  // namespace stocks::model

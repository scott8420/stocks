#include "model/Demo.hpp"

#include <json.hpp>

#include <cmath>
#include <cstdint>
#include <map>

// model/Demo.cpp -- a seeded random walk per symbol, dressed as Yahoo JSON.

namespace stocks::model {

using nlohmann::json;

namespace {

struct Known { const char* name; double base; const char* exch; const char* type; const char* cur; };

const std::map<std::string, Known>& known() {
    static const std::map<std::string, Known> k = {
        {"^GSPC",   {"S&P 500",                   6050,  "SNP",       "INDEX",          "USD"}},
        {"^IXIC",   {"NASDAQ Composite",          19800, "Nasdaq GIDS","INDEX",         "USD"}},
        {"^DJI",    {"Dow Jones Industrial Average", 44100, "DJI",    "INDEX",          "USD"}},
        {"AAPL",    {"Apple Inc.",                242,   "NasdaqGS",  "EQUITY",         "USD"}},
        {"MSFT",    {"Microsoft Corporation",     448,   "NasdaqGS",  "EQUITY",         "USD"}},
        {"NVDA",    {"NVIDIA Corporation",        138,   "NasdaqGS",  "EQUITY",         "USD"}},
        {"GOOGL",   {"Alphabet Inc.",             176,   "NasdaqGS",  "EQUITY",         "USD"}},
        {"AMZN",    {"Amazon.com, Inc.",          227,   "NasdaqGS",  "EQUITY",         "USD"}},
        {"TSLA",    {"Tesla, Inc.",               410,   "NasdaqGS",  "EQUITY",         "USD"}},
        {"^RUT",    {"Russell 2000",              2390,  "Russell",   "INDEX",          "USD"}},
        {"META",    {"Meta Platforms, Inc.",      612,   "NasdaqGS",  "EQUITY",         "USD"}},
        {"BTC-USD", {"Bitcoin USD",               97000, "CCC",       "CRYPTOCURRENCY", "USD"}},
    };
    return k;
}

// splitmix64: small, good enough, the same everywhere.
struct Rng {
    std::uint64_t s;
    double next() {   // [0, 1)
        std::uint64_t z = (s += 0x9e3779b97f4a7c15ULL);
        z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
        z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
        z ^= z >> 31;
        return static_cast<double>(z >> 11) / 9007199254740992.0;
    }
    double gauss() {
        double u = next(), v = next();
        if (u < 1e-12) u = 1e-12;
        return std::sqrt(-2.0 * std::log(u)) * std::cos(6.283185307179586 * v);
    }
};

std::uint64_t hash(const std::string& s) {
    std::uint64_t h = 1469598103934665603ULL;
    for (unsigned char c : s) { h ^= c; h *= 1099511628211ULL; }
    return h;
}

}  // namespace

std::string demo_chart_json(const std::string& symbol, Range r, long long now) {
    const auto& kn = known();
    auto it = kn.find(symbol);
    Rng seed{hash(symbol)};
    const Known k = it != kn.end() ? it->second
                                   : Known{nullptr, 20 + seed.next() * 380, "NasdaqGS", "EQUITY", "USD"};
    const std::string name = k.name ? k.name : symbol + " Holdings";

    // Points and spacing per range.
    int n = 78; long long dt = 300;
    switch (r) {
        case Range::D1:  n = 78;  dt = 300;     break;
        case Range::D5:  n = 65;  dt = 1800;    break;
        case Range::M1:  n = 22;  dt = 86400;   break;
        case Range::M6:  n = 126; dt = 86400;   break;
        case Range::YTD: n = 240; dt = 86400;   break;
        case Range::Y1:  n = 252; dt = 86400;   break;
        case Range::Y5:  n = 260; dt = 604800;  break;
    }
    const double vol = k.type == std::string("CRYPTOCURRENCY") ? 0.012 : 0.006;
    const double step_vol = vol * std::sqrt(static_cast<double>(dt) / 300.0) * 0.12;

    // The day's walk decides today's price, so every range ends at the same
    // price: the list, the 1D chart and the 1Y chart agree.
    Rng day{hash(symbol) ^ static_cast<std::uint64_t>(now / 86400)};
    const double prev_close = k.base * (1 + (day.next() - 0.5) * 0.04);
    std::vector<double> d1(78);
    double p = prev_close;
    for (auto& v : d1) { p *= 1 + day.gauss() * vol * 0.35 + 0.00005; v = p; }
    const double price = d1.back();

    std::vector<double> c(static_cast<std::size_t>(n));
    if (r == Range::D1) c = d1;
    else {
        // Walk backwards from today's price.
        Rng w{hash(symbol) ^ (static_cast<std::uint64_t>(r) * 7919)};
        double q = price;
        for (int i = n - 1; i >= 0; --i) {
            c[static_cast<std::size_t>(i)] = q;
            q /= 1 + w.gauss() * step_vol + 0.0004;
        }
    }

    json ts = json::array(), cl = json::array(), op = json::array();
    const long long start = now - static_cast<long long>(n - 1) * dt;
    for (int i = 0; i < n; ++i) {
        ts.push_back(start + static_cast<long long>(i) * dt);
        cl.push_back(c[static_cast<std::size_t>(i)]);
        op.push_back(i == 0 ? prev_close : c[static_cast<std::size_t>(i - 1)]);
    }
    double hi = d1[0], lo = d1[0];
    for (double v : d1) { hi = std::max(hi, v); lo = std::min(lo, v); }

    json meta = {
        {"currency", k.cur},
        {"symbol", symbol},
        {"exchangeName", k.exch},
        {"fullExchangeName", k.exch},
        {"instrumentType", k.type},
        {"regularMarketTime", now},
        {"gmtoffset", -18000},
        {"timezone", "EST"},
        {"regularMarketPrice", price},
        {"fiftyTwoWeekHigh", price * 1.18},
        {"fiftyTwoWeekLow", price * 0.71},
        {"regularMarketDayHigh", hi},
        {"regularMarketDayLow", lo},
        {"regularMarketVolume", std::floor(2.0e7 + Rng{hash(symbol)}.next() * 6.0e7)},
        {"longName", name},
        {"shortName", name},
        {"chartPreviousClose", r == Range::D1 ? prev_close : c.front()},
    };
    if (r == Range::D1) meta["previousClose"] = prev_close;

    json j = {{"chart", {{"result", json::array({{
                  {"meta", meta},
                  {"timestamp", ts},
                  {"indicators", {{"quote", json::array({{{"close", cl}, {"open", op}}})}}},
              }})},
              {"error", nullptr}}}};
    return j.dump();
}

}  // namespace stocks::model

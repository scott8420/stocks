#include "model/Quote.hpp"

#include <json.hpp>

#include <algorithm>
#include <cctype>
#include <cstdio>

// model/Quote.cpp -- parsing Yahoo's chart JSON, the ranges, the URL. No GTK.

namespace stocks::model {

using nlohmann::json;

const std::vector<RangeSpec>& ranges() {
    // interval choices keep every range under ~400 points: enough for a smooth
    // line, small enough to fetch on every click.
    static const std::vector<RangeSpec> r = {
        {Range::D1,  "1D",  "1d",  "5m"},
        {Range::D5,  "5D",  "5d",  "30m"},
        {Range::M1,  "1M",  "1mo", "1d"},
        {Range::M6,  "6M",  "6mo", "1d"},
        {Range::YTD, "YTD", "ytd", "1d"},
        {Range::Y1,  "1Y",  "1y",  "1d"},
        {Range::Y5,  "5Y",  "5y",  "1wk"},
    };
    return r;
}

const RangeSpec& spec(Range r) {
    for (const auto& s : ranges())
        if (s.range == r) return s;
    return ranges().front();
}

std::optional<Range> range_from_label(std::string_view label) {
    for (const auto& s : ranges())
        if (label == s.label) return s.range;
    return std::nullopt;
}

namespace {

double num(const json& o, const char* key) {
    auto it = o.find(key);
    if (it == o.end() || !it->is_number()) return kNaN;
    return it->get<double>();
}
std::string str(const json& o, const char* key) {
    auto it = o.find(key);
    if (it == o.end() || !it->is_string()) return {};
    return it->get<std::string>();
}
void fail(std::string* err, std::string msg) {
    if (err) *err = std::move(msg);
}

}  // namespace

std::optional<Series> parse_chart(std::string_view text, std::string* err) {
    json j = json::parse(text.begin(), text.end(), nullptr, false);
    if (j.is_discarded() || !j.is_object()) { fail(err, "not JSON"); return std::nullopt; }
    auto chart = j.find("chart");
    if (chart == j.end() || !chart->is_object()) { fail(err, "no chart"); return std::nullopt; }
    if (auto e = chart->find("error"); e != chart->end() && e->is_object()) {
        std::string d = str(*e, "description");
        fail(err, d.empty() ? str(*e, "code") : d);
        return std::nullopt;
    }
    auto result = chart->find("result");
    if (result == chart->end() || !result->is_array() || result->empty()) {
        fail(err, "no result");
        return std::nullopt;
    }
    const json& r = (*result)[0];
    auto meta_it = r.find("meta");
    if (meta_it == r.end() || !meta_it->is_object()) { fail(err, "no meta"); return std::nullopt; }
    const json& m = *meta_it;

    Series s;
    s.symbol     = str(m, "symbol");
    s.currency   = str(m, "currency");
    s.instrument = str(m, "instrumentType");
    s.exchange   = str(m, "fullExchangeName");
    if (s.exchange.empty()) s.exchange = str(m, "exchangeName");
    s.name = str(m, "longName");
    if (s.name.empty()) s.name = str(m, "shortName");
    if (s.name.empty()) s.name = s.symbol;
    s.price      = num(m, "regularMarketPrice");
    s.prev_close = num(m, "previousClose");
    if (std::isnan(s.prev_close)) s.prev_close = num(m, "chartPreviousClose");
    s.day_high   = num(m, "regularMarketDayHigh");
    s.day_low    = num(m, "regularMarketDayLow");
    s.wk52_high  = num(m, "fiftyTwoWeekHigh");
    s.wk52_low   = num(m, "fiftyTwoWeekLow");
    s.volume     = num(m, "regularMarketVolume");
    if (double mt = num(m, "regularMarketTime"); !std::isnan(mt)) s.market_time = static_cast<long long>(mt);
    if (double go = num(m, "gmtoffset"); !std::isnan(go)) s.gmtoffset = static_cast<int>(go);
    s.tz = str(m, "timezone");

    if (s.symbol.empty()) { fail(err, "no symbol"); return std::nullopt; }

    // The series. Yahoo pads with nulls (a minute with no trade); a null close
    // drops its timestamp too, so t and c stay the same length.
    const json* ts = nullptr;
    if (auto it = r.find("timestamp"); it != r.end() && it->is_array()) ts = &*it;
    const json* closes = nullptr;
    const json* opens = nullptr;
    if (auto ind = r.find("indicators"); ind != r.end() && ind->is_object())
        if (auto q = ind->find("quote"); q != ind->end() && q->is_array() && !q->empty()) {
            const json& q0 = (*q)[0];
            if (auto c = q0.find("close"); c != q0.end() && c->is_array()) closes = &*c;
            if (auto o = q0.find("open"); o != q0.end() && o->is_array()) opens = &*o;
        }
    if (ts && closes) {
        const std::size_t n = std::min(ts->size(), closes->size());
        for (std::size_t i = 0; i < n; ++i) {
            const json& cv = (*closes)[i];
            const json& tv = (*ts)[i];
            if (!cv.is_number() || !tv.is_number()) continue;
            s.t.push_back(tv.get<long long>());
            s.c.push_back(cv.get<double>());
        }
    }
    if (opens)
        for (const auto& o : *opens)
            if (o.is_number()) { s.open = o.get<double>(); break; }

    // A quote with no price but a series: the last close is the price.
    if (std::isnan(s.price) && !s.c.empty()) s.price = s.c.back();
    if (std::isnan(s.price)) { fail(err, "no price"); return std::nullopt; }
    return s;
}

std::string chart_url(const std::string& symbol, Range r, const std::string& host) {
    std::string enc;
    for (unsigned char ch : symbol) {
        if (std::isalnum(ch) || ch == '.' || ch == '-' || ch == '_') enc += static_cast<char>(ch);
        else {
            char buf[4];
            std::snprintf(buf, sizeof buf, "%%%02X", ch);
            enc += buf;
        }
    }
    const auto& s = spec(r);
    return "https://" + host + "/v8/finance/chart/" + enc + "?range=" + s.yrange +
           "&interval=" + s.interval + "&includePrePost=false";
}

std::optional<std::string> normalize_symbol(std::string_view raw) {
    std::size_t b = 0, e = raw.size();
    while (b < e && std::isspace(static_cast<unsigned char>(raw[b]))) ++b;
    while (e > b && std::isspace(static_cast<unsigned char>(raw[e - 1]))) --e;
    std::string out;
    for (std::size_t i = b; i < e; ++i) {
        unsigned char ch = static_cast<unsigned char>(raw[i]);
        if (std::isalnum(ch)) out += static_cast<char>(std::toupper(ch));
        else if (ch == '.' || ch == '^' || ch == '=' || ch == '-') out += static_cast<char>(ch);
        else return std::nullopt;
    }
    if (out.empty() || out.size() > 20) return std::nullopt;
    return out;
}

}  // namespace stocks::model

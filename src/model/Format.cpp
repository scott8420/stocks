#include "model/Format.hpp"

#include <cmath>
#include <cstdio>
#include <ctime>

// model/Format.cpp -- numbers and times as text. No GTK, no locale: the UI
// reads the same on every machine (a locale pass is a later stone).

namespace stocks::model {

namespace {

std::string group(const std::string& digits) {
    std::string out;
    const int n = static_cast<int>(digits.size());
    for (int i = 0; i < n; ++i) {
        if (i > 0 && (n - i) % 3 == 0) out += ',';
        out += digits[static_cast<std::size_t>(i)];
    }
    return out;
}

// |v| with `dec` decimals and thousands commas, no sign.
std::string fixed_grouped(double v, int dec) {
    char buf[64];
    std::snprintf(buf, sizeof buf, "%.*f", dec, std::fabs(v));
    std::string s(buf);
    const auto dot = s.find('.');
    const std::string ip = s.substr(0, dot);
    const std::string fp = dot == std::string::npos ? "" : s.substr(dot);
    return group(ip) + fp;
}

std::tm at(long long t, int off) {
    std::time_t tt = static_cast<std::time_t>(t + off);
    std::tm tm{};
    gmtime_r(&tt, &tm);
    return tm;
}

const char* kMon[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                      "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
const char* kMonth[] = {"January", "February", "March",     "April",   "May",      "June",
                        "July",    "August",   "September", "October", "November", "December"};

}  // namespace

std::string fmt_price(double v) {
    if (std::isnan(v)) return "\u2014";
    const int dec = std::fabs(v) < 1.0 && v != 0 ? 4 : 2;
    return (v < 0 ? "-" : "") + fixed_grouped(v, dec);
}

std::string fmt_change(double v) {
    if (std::isnan(v)) return "\u2014";
    const int dec = std::fabs(v) < 0.01 && v != 0 ? 4 : 2;
    return (v < 0 ? "-" : "+") + fixed_grouped(v, dec);
}

std::string fmt_pct(double v) {
    if (std::isnan(v)) return "\u2014";
    return (v < 0 ? "-" : "+") + fixed_grouped(v, 2) + "%";
}

std::string fmt_compact(double v) {
    if (std::isnan(v)) return "\u2014";
    const double a = std::fabs(v);
    const char* sfx = "";
    double d = a;
    if (a >= 1e12)      { d = a / 1e12; sfx = "T"; }
    else if (a >= 1e9)  { d = a / 1e9;  sfx = "B"; }
    else if (a >= 1e6)  { d = a / 1e6;  sfx = "M"; }
    else if (a >= 1e3)  { d = a / 1e3;  sfx = "K"; }
    char buf[64];
    if (*sfx) std::snprintf(buf, sizeof buf, "%s%.2f%s", v < 0 ? "-" : "", d, sfx);
    else      std::snprintf(buf, sizeof buf, "%s%.0f", v < 0 ? "-" : "", d);
    return buf;
}

int direction(double change) {
    if (std::isnan(change) || change == 0) return 0;
    return change > 0 ? 1 : -1;
}

std::string fmt_clock(long long t, int off) {
    const std::tm tm = at(t, off);
    int h = tm.tm_hour % 12;
    if (h == 0) h = 12;
    char buf[32];
    std::snprintf(buf, sizeof buf, "%d:%02d %s", h, tm.tm_min, tm.tm_hour < 12 ? "AM" : "PM");
    return buf;
}

std::string fmt_day(long long t, int off) {
    const std::tm tm = at(t, off);
    return std::string(kMon[tm.tm_mon]) + " " + std::to_string(tm.tm_mday);
}

std::string fmt_day_year(long long t, int off) {
    const std::tm tm = at(t, off);
    return fmt_day(t, off) + ", " + std::to_string(tm.tm_year + 1900);
}

std::string fmt_month_year(long long t, int off) {
    const std::tm tm = at(t, off);
    return std::string(kMon[tm.tm_mon]) + " " + std::to_string(tm.tm_year + 1900);
}

std::string fmt_long_date(long long t, int off) {
    const std::tm tm = at(t, off);
    return std::string(kMonth[tm.tm_mon]) + " " + std::to_string(tm.tm_mday);
}

std::vector<double> nice_ticks(double lo, double hi, int want) {
    std::vector<double> out;
    if (std::isnan(lo) || std::isnan(hi) || want < 1) return out;
    if (hi < lo) std::swap(lo, hi);
    if (hi == lo) { out.push_back(lo); return out; }
    const double raw = (hi - lo) / want;
    const double mag = std::pow(10.0, std::floor(std::log10(raw)));
    const double r = raw / mag;
    const double step = (r < 1.5 ? 1 : r < 3 ? 2 : r < 7 ? 5 : 10) * mag;
    for (double v = std::ceil(lo / step) * step; v <= hi + step * 1e-9; v += step)
        out.push_back(std::fabs(v) < step * 1e-9 ? 0.0 : v);
    return out;
}

}  // namespace stocks::model

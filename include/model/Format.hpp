#pragma once
// model/Format -- every number and time the UI shows, as text. GTK-free, so
// the selftest pins the exact strings (a price that reads "1234.5" instead of
// "1,234.50" is a bug a user sees on every row).
#include <string>
#include <vector>

namespace stocks::model {

// 1234.5 -> "1,234.50"; under 1 -> 4 decimals ("0.1234"); NaN -> an em dash.
std::string fmt_price(double v);
// +1.234 -> "+1.23"; -0.5 -> "-0.50"; NaN -> an em dash.
std::string fmt_change(double v);
// +0.5432 -> "+0.54%"; NaN -> an em dash.
std::string fmt_pct(double v);
// 12345678 -> "12.35M"; 1.2e9 -> "1.20B"; 999 -> "999"; NaN -> an em dash.
std::string fmt_compact(double v);

// -1, 0, +1 by sign; NaN -> 0. The colour of a row, a pill, a chart.
int direction(double change);

// Epoch seconds at an exchange offset -> text for the chart.
std::string fmt_clock(long long t, int gmtoffset);       // "3:45 PM"
std::string fmt_day(long long t, int gmtoffset);         // "Dec 3"
std::string fmt_day_year(long long t, int gmtoffset);    // "Dec 3, 2026"
std::string fmt_month_year(long long t, int gmtoffset);  // "Dec 2026"
std::string fmt_long_date(long long t, int gmtoffset);   // "December 10"

// Round tick values covering [lo, hi], about `want` of them.
std::vector<double> nice_ticks(double lo, double hi, int want = 4);

}  // namespace stocks::model

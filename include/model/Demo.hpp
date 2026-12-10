#pragma once
// model/Demo -- offline quotes, shaped EXACTLY like Yahoo's chart JSON so they
// go through parse_chart() like the real thing (CANON: fixture data through
// the real seam). `stocks --demo` (or STOCKS_DEMO=1) uses it instead of the
// network: for screenshots, for a train, for a sandbox with no internet.
//
// Deterministic: the same symbol, range and `now` give the same bytes, so a
// demo screenshot is reproducible and the selftest can pin it.
#include "model/Quote.hpp"

#include <string>

namespace stocks::model {

std::string demo_chart_json(const std::string& symbol, Range r, long long now);

}  // namespace stocks::model

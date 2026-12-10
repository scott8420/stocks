#pragma once
// model/Look -- the GTK-free half of Stocks' skin (Cairn's look stone, made
// Stocks' own). The colours a row, a pill and the window take are decided
// here, as names; resources/look.css owns what each name looks like, and the
// selftest checks the two agree.
#include <string>
#include <string_view>
#include <vector>

namespace stocks::model::look {

// The window moods: the glow behind everything follows the selected symbol.
// "up" (green), "down" (red), "flat" (no quote yet). CSS: window.look.tint-<name>.
const std::vector<std::string>& tints();
const char* tint_for(int direction);

// Eight avatar hues, so each symbol gets its own colour dot. CSS: .hue-<n>.
inline constexpr int kHues = 8;
int hue_for(std::string_view symbol);   // stable: the same symbol, the same hue

// The tint names a stylesheet defines a window rule for (`window.look.tint-x {`).
std::vector<std::string> css_tints(std::string_view css);
// The .hue-<n> classes a stylesheet defines.
std::vector<int> css_hues(std::string_view css);
// True when a CSS comment holds a double hyphen (GTK's parser has been unkind
// to them; the house rule is none).
bool css_comment_has_double_hyphen(std::string_view css);

}  // namespace stocks::model::look

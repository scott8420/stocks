#include "model/Look.hpp"

#include <algorithm>
#include <cctype>

namespace stocks::model::look {

const std::vector<std::string>& tints() {
    static const std::vector<std::string> t = {"up", "down", "flat"};
    return t;
}

const char* tint_for(int direction) {
    return direction > 0 ? "up" : direction < 0 ? "down" : "flat";
}

int hue_for(std::string_view symbol) {
    unsigned h = 2166136261u;
    for (unsigned char c : symbol) { h ^= c; h *= 16777619u; }
    return static_cast<int>(h % kHues);
}

std::vector<std::string> css_tints(std::string_view css) {
    std::vector<std::string> out;
    const std::string_view key = "window.look.tint-";
    std::size_t at = 0;
    while ((at = css.find(key, at)) != std::string_view::npos) {
        std::size_t b = at + key.size(), e = b;
        while (e < css.size() && (std::isalnum(static_cast<unsigned char>(css[e])) || css[e] == '_')) ++e;
        std::size_t k = e;
        while (k < css.size() && css[k] == ' ') ++k;
        if (k < css.size() && css[k] == '{') {
            std::string t(css.substr(b, e - b));
            if (std::find(out.begin(), out.end(), t) == out.end()) out.push_back(t);
        }
        at = e;
    }
    return out;
}

std::vector<int> css_hues(std::string_view css) {
    std::vector<int> out;
    const std::string_view key = ".hue-";
    std::size_t at = 0;
    while ((at = css.find(key, at)) != std::string_view::npos) {
        std::size_t b = at + key.size(), e = b;
        while (e < css.size() && std::isdigit(static_cast<unsigned char>(css[e]))) ++e;
        if (e > b) {
            int n = std::stoi(std::string(css.substr(b, e - b)));
            if (std::find(out.begin(), out.end(), n) == out.end()) out.push_back(n);
        }
        at = e;
    }
    std::sort(out.begin(), out.end());
    return out;
}

bool css_comment_has_double_hyphen(std::string_view css) {
    std::size_t at = 0;
    while ((at = css.find("/*", at)) != std::string_view::npos) {
        std::size_t end = css.find("*/", at + 2);
        if (end == std::string_view::npos) end = css.size();
        if (css.substr(at, end - at).find("--") != std::string_view::npos) return true;
        at = end;
    }
    return false;
}

}  // namespace stocks::model::look

#include "Sparkline.hpp"

#include <algorithm>
#include <cmath>

namespace stocks {

Sparkline::Sparkline() {
    set_name("row.sparkline");
    set_content_width(72);
    set_content_height(30);
    set_draw_func(sigc::mem_fun(*this, &Sparkline::draw));
}

void Sparkline::set(std::vector<double> closes, double baseline, int dir) {
    m_c = std::move(closes);
    m_base = baseline;
    m_dir = dir;
    queue_draw();
}

void Sparkline::draw(const Cairo::RefPtr<Cairo::Context>& cr, int w, int h) {
    if (m_c.size() < 2) return;
    double lo = *std::min_element(m_c.begin(), m_c.end());
    double hi = *std::max_element(m_c.begin(), m_c.end());
    if (!std::isnan(m_base)) { lo = std::min(lo, m_base); hi = std::max(hi, m_base); }
    if (hi - lo < 1e-12) { hi += 1; lo -= 1; }
    const double pad = 3;
    auto X = [&](std::size_t i) { return pad + (w - 2 * pad) * double(i) / double(m_c.size() - 1); };
    auto Y = [&](double v) { return pad + (h - 2 * pad) * (1 - (v - lo) / (hi - lo)); };

    if (!std::isnan(m_base)) {
        cr->set_source_rgba(1, 1, 1, 0.28);
        cr->set_line_width(1);
        const std::vector<double> dash{2, 2};
        cr->set_dash(dash, 0);
        cr->move_to(pad, std::round(Y(m_base)) + 0.5);
        cr->line_to(w - pad, std::round(Y(m_base)) + 0.5);
        cr->stroke();
        cr->unset_dash();
    }
    const double r = m_dir < 0 ? 0.984 : m_dir > 0 ? 0.204 : 0.80;
    const double g = m_dir < 0 ? 0.443 : m_dir > 0 ? 0.827 : 0.82;
    const double b = m_dir < 0 ? 0.522 : m_dir > 0 ? 0.600 : 0.88;
    cr->move_to(X(0), Y(m_c[0]));
    for (std::size_t i = 1; i < m_c.size(); ++i) cr->line_to(X(i), Y(m_c[i]));
    cr->set_source_rgb(r, g, b);
    cr->set_line_width(1.6);
    cr->set_line_join(Cairo::Context::LineJoin::ROUND);
    cr->stroke();
}

}  // namespace stocks

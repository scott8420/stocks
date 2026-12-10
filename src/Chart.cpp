#include "Chart.hpp"
#include "model/Format.hpp"

#include <gtkmm/eventcontrollermotion.h>
#include <pangomm/layout.h>

#include <algorithm>
#include <cmath>

namespace stocks {

namespace {
struct Rgb { double r, g, b; };
Rgb colour(int dir) {
    if (dir > 0) return {0.204, 0.827, 0.600};   // #34d399
    if (dir < 0) return {0.984, 0.443, 0.522};   // #fb7185
    return {0.506, 0.549, 0.973};                // #818cf8
}
}  // namespace

Chart::Chart() {
    set_name("detail.chart");
    set_content_height(300);
    set_hexpand(true);
    set_vexpand(true);
    set_draw_func(sigc::mem_fun(*this, &Chart::draw));
    auto motion = Gtk::EventControllerMotion::create();
    motion->signal_motion().connect([this](double x, double) { m_hover_x = x; queue_draw(); });
    motion->signal_leave().connect([this]() { m_hover_x = -1; queue_draw(); });
    add_controller(motion);
}

Chart::~Chart() = default;

void Chart::set_data(const model::Series& s, model::Range r, double baseline, int dir) {
    m_t = s.t;
    m_c = s.c;
    m_off = s.gmtoffset;
    m_range = r;
    m_base = baseline;
    m_dir = dir;
    m_message.clear();
    queue_draw();
}

void Chart::clear(const std::string& message) {
    m_t.clear();
    m_c.clear();
    m_message = message;
    queue_draw();
}

std::string Chart::time_label(long long t, bool hover) const {
    switch (m_range) {
        case model::Range::D1:  return model::fmt_clock(t, m_off);
        case model::Range::D5:  return hover ? model::fmt_day(t, m_off) + " " + model::fmt_clock(t, m_off)
                                             : model::fmt_day(t, m_off);
        case model::Range::M1:
        case model::Range::M6:
        case model::Range::YTD: return hover ? model::fmt_day_year(t, m_off) : model::fmt_day(t, m_off);
        case model::Range::Y1:  return hover ? model::fmt_day_year(t, m_off) : model::fmt_month_year(t, m_off);
        case model::Range::Y5:  return hover ? model::fmt_day_year(t, m_off) : model::fmt_month_year(t, m_off);
    }
    return {};
}

void Chart::draw(const Cairo::RefPtr<Cairo::Context>& cr, int w, int h) {
    auto text = [&](const std::string& s, double x, double y, double alpha, bool bold, double align) {
        auto layout = create_pango_layout(s);
        Pango::FontDescription fd;
        fd.set_family("Sans");
        fd.set_size(9 * PANGO_SCALE);
        if (bold) fd.set_weight(Pango::Weight::BOLD);
        layout->set_font_description(fd);
        int tw = 0, th = 0;
        layout->get_pixel_size(tw, th);
        cr->set_source_rgba(1, 1, 1, alpha);
        cr->move_to(x - tw * align, y - th / 2.0);
        layout->show_in_cairo_context(cr);
        return std::pair<int, int>{tw, th};
    };

    if (m_c.size() < 2) {
        text(m_message.empty() ? "No data" : m_message, w / 2.0, h / 2.0, 0.55, false, 0.5);
        return;
    }

    double lo = *std::min_element(m_c.begin(), m_c.end());
    double hi = *std::max_element(m_c.begin(), m_c.end());
    if (!std::isnan(m_base)) { lo = std::min(lo, m_base); hi = std::max(hi, m_base); }
    if (hi - lo < 1e-12) { hi += 1; lo -= 1; }
    const double span = hi - lo;
    lo -= span * 0.06;
    hi += span * 0.06;

    // The price column is as wide as its widest label.
    const auto ticks = model::nice_ticks(lo, hi, 4);
    double label_w = 40;
    for (double v : ticks) {
        auto l = create_pango_layout(model::fmt_price(v));
        Pango::FontDescription fd;
        fd.set_family("Sans");
        fd.set_size(9 * PANGO_SCALE);
        l->set_font_description(fd);
        int tw = 0, th = 0;
        l->get_pixel_size(tw, th);
        label_w = std::max(label_w, double(tw));
    }
    const double left = 8, right = label_w + 18, top = 34, bottom = 28;
    const double pw = w - left - right, ph = h - top - bottom;
    if (pw < 40 || ph < 40) return;
    const std::size_t n = m_c.size();
    auto X = [&](std::size_t i) { return left + pw * double(i) / double(n - 1); };
    auto Y = [&](double v) { return top + ph * (1 - (v - lo) / (hi - lo)); };

    // Grid + price labels.
    cr->set_line_width(1);
    for (double v : ticks) {
        const double y = std::round(Y(v)) + 0.5;
        cr->set_source_rgba(1, 1, 1, 0.08);
        cr->move_to(left, y);
        cr->line_to(left + pw, y);
        cr->stroke();
        text(model::fmt_price(v), left + pw + 8, y, 0.50, false, 0.0);
    }

    // Time labels: about five, evenly by index.
    const int marks = std::max(2, std::min(5, static_cast<int>(pw / 110)));
    for (int k = 0; k <= marks; ++k) {
        const std::size_t i = static_cast<std::size_t>(std::round(double(n - 1) * k / marks));
        const double align = k == 0 ? 0.0 : k == marks ? 1.0 : 0.5;
        text(time_label(m_t[i], false), X(i), h - bottom / 2.0, 0.50, false, align);
    }

    // The previous close.
    if (!std::isnan(m_base)) {
        const double y = std::round(Y(m_base)) + 0.5;
        cr->set_source_rgba(1, 1, 1, 0.35);
        const std::vector<double> dash{3, 4};
        cr->set_dash(dash, 0);
        cr->move_to(left, y);
        cr->line_to(left + pw, y);
        cr->stroke();
        cr->unset_dash();
    }

    const Rgb c = colour(m_dir);
    // The fill under the line.
    cr->move_to(X(0), Y(m_c[0]));
    for (std::size_t i = 1; i < n; ++i) cr->line_to(X(i), Y(m_c[i]));
    cr->line_to(X(n - 1), top + ph);
    cr->line_to(X(0), top + ph);
    cr->close_path();
    auto grad = Cairo::LinearGradient::create(0, top, 0, top + ph);
    grad->add_color_stop_rgba(0, c.r, c.g, c.b, 0.38);
    grad->add_color_stop_rgba(1, c.r, c.g, c.b, 0.0);
    cr->set_source(grad);
    cr->fill();

    // The line, with a soft glow under it.
    auto path = [&] {
        cr->move_to(X(0), Y(m_c[0]));
        for (std::size_t i = 1; i < n; ++i) cr->line_to(X(i), Y(m_c[i]));
    };
    cr->set_line_join(Cairo::Context::LineJoin::ROUND);
    cr->set_line_cap(Cairo::Context::LineCap::ROUND);
    path();
    cr->set_source_rgba(c.r, c.g, c.b, 0.25);
    cr->set_line_width(6);
    cr->stroke();
    path();
    cr->set_source_rgb(c.r, c.g, c.b);
    cr->set_line_width(2.2);
    cr->stroke();

    // The crosshair.
    if (m_hover_x >= left && m_hover_x <= left + pw) {
        const std::size_t i = static_cast<std::size_t>(
            std::clamp(std::round((m_hover_x - left) / pw * double(n - 1)), 0.0, double(n - 1)));
        const double x = std::round(X(i)) + 0.5, y = Y(m_c[i]);
        cr->set_source_rgba(1, 1, 1, 0.45);
        cr->set_line_width(1);
        cr->move_to(x, top);
        cr->line_to(x, top + ph);
        cr->stroke();
        cr->arc(x, y, 5, 0, 2 * M_PI);
        cr->set_source_rgb(1, 1, 1);
        cr->fill_preserve();
        cr->set_source_rgb(c.r, c.g, c.b);
        cr->set_line_width(2.5);
        cr->stroke();

        // The readout: price + time in a glass chip at the top.
        const std::string label = model::fmt_price(m_c[i]) + "   " + time_label(m_t[i], true);
        auto layout = create_pango_layout(label);
        Pango::FontDescription fd;
        fd.set_family("Sans");
        fd.set_size(10 * PANGO_SCALE);
        fd.set_weight(Pango::Weight::BOLD);
        layout->set_font_description(fd);
        int tw = 0, th = 0;
        layout->get_pixel_size(tw, th);
        const double bw = tw + 20, bh = th + 10;
        const double bx = std::clamp(x - bw / 2, left, left + pw - bw), by = 0;
        const double rad = 8;
        cr->begin_new_sub_path();
        cr->arc(bx + bw - rad, by + rad, rad, -M_PI / 2, 0);
        cr->arc(bx + bw - rad, by + bh - rad, rad, 0, M_PI / 2);
        cr->arc(bx + rad, by + bh - rad, rad, M_PI / 2, M_PI);
        cr->arc(bx + rad, by + rad, rad, M_PI, 1.5 * M_PI);
        cr->close_path();
        cr->set_source_rgba(0.08, 0.09, 0.18, 0.88);
        cr->fill_preserve();
        cr->set_source_rgba(1, 1, 1, 0.18);
        cr->set_line_width(1);
        cr->stroke();
        cr->set_source_rgb(1, 1, 1);
        cr->move_to(bx + 10, by + 5);
        layout->show_in_cairo_context(cr);
    }
}

}  // namespace stocks

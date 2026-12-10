#include "Ticker.hpp"

#include <gdkmm/frameclock.h>
#include <gtkmm/eventcontrollermotion.h>
#include <gtkmm/gestureclick.h>
#include <pangomm/layout.h>

#include <cmath>

namespace stocks {

namespace {
constexpr double kGap = 44;        // between items
constexpr double kSpeed = 40;      // px per second
constexpr double kPad = 14;        // left / right inset when static
}  // namespace

Ticker::Ticker() {
    set_name("shell.ticker");
    set_content_height(34);
    set_hexpand(true);
    set_draw_func(sigc::mem_fun(*this, &Ticker::draw));
    set_cursor(Gdk::Cursor::create("pointer"));

    auto motion = Gtk::EventControllerMotion::create();
    motion->signal_enter().connect([this](double, double) { m_hover = true; });
    motion->signal_leave().connect([this]() { m_hover = false; m_last_us = 0; });
    add_controller(motion);

    auto click = Gtk::GestureClick::create();
    click->signal_released().connect([this](int, double x, double) {
        const std::string s = hit(x);
        if (!s.empty()) m_activated.emit(s);
    });
    add_controller(click);

    m_tick_id = add_tick_callback(sigc::mem_fun(*this, &Ticker::on_tick));
}

Ticker::~Ticker() {
    if (m_tick_id) remove_tick_callback(m_tick_id);
}

void Ticker::set_items(std::vector<Item> items) {
    m_items = std::move(items);
    queue_draw();
}

void Ticker::set_scroll(bool always) {
    m_always = always;
    queue_draw();
}

bool Ticker::on_tick(const Glib::RefPtr<Gdk::FrameClock>& clock) {
    const gint64 now = clock->get_frame_time();
    if (m_scrolling && !m_hover && m_total > 0) {
        if (m_last_us) m_offset = std::fmod(m_offset + kSpeed * double(now - m_last_us) / 1e6, m_total);
        m_last_us = now;
        queue_draw();
    } else {
        m_last_us = 0;
    }
    return true;   // keep ticking
}

std::string Ticker::hit(double x) const {
    for (const auto& s : m_spans)
        if (x >= s.x0 && x < s.x1) return s.symbol;
    return {};
}

void Ticker::draw(const Cairo::RefPtr<Cairo::Context>& cr, int w, int h) {
    m_spans.clear();
    if (m_items.empty()) return;

    auto layout_for = [&](const std::string& text, bool bold) {
        auto l = create_pango_layout(text);
        Pango::FontDescription fd;
        fd.set_family("Sans");
        fd.set_size(10 * PANGO_SCALE);
        fd.set_weight(bold ? Pango::Weight::BOLD : Pango::Weight::NORMAL);
        l->set_font_description(fd);
        return l;
    };

    // Measure: label, price, change, each with a little space.
    struct Parts { Glib::RefPtr<Pango::Layout> a, b, c; double wa, wb, wc, w; };
    std::vector<Parts> parts;
    double total = 0;
    for (const auto& it : m_items) {
        Parts p{layout_for(it.label, true), layout_for(it.price, false), layout_for(it.change, true), 0, 0, 0, 0};
        int tw = 0, th = 0;
        p.a->get_pixel_size(tw, th); p.wa = tw;
        p.b->get_pixel_size(tw, th); p.wb = tw;
        p.c->get_pixel_size(tw, th); p.wc = tw;
        p.w = p.wa + 8 + p.wb + 8 + p.wc;
        total += p.w;
        parts.push_back(p);
    }

    const double fit_gap = parts.size() > 1 ? (w - 2 * kPad - total) / double(parts.size() - 1) : 0;
    m_scrolling = m_always || (parts.size() > 1 ? fit_gap < kGap : total + 2 * kPad > w);
    m_total = total + kGap * double(parts.size());

    auto draw_item = [&](const Parts& p, const Item& it, double x) {
        const double cy = h / 2.0;
        int tw = 0, th = 0;
        p.a->get_pixel_size(tw, th);
        cr->set_source_rgba(1, 1, 1, 0.95);
        cr->move_to(x, cy - th / 2.0);
        p.a->show_in_cairo_context(cr);
        cr->set_source_rgba(1, 1, 1, 0.70);
        cr->move_to(x + p.wa + 8, cy - th / 2.0);
        p.b->show_in_cairo_context(cr);
        if (it.dir > 0)      cr->set_source_rgb(0.204, 0.827, 0.600);
        else if (it.dir < 0) cr->set_source_rgb(0.984, 0.443, 0.522);
        else                 cr->set_source_rgba(1, 1, 1, 0.6);
        cr->move_to(x + p.wa + 8 + p.wb + 8, cy - th / 2.0);
        p.c->show_in_cairo_context(cr);
        m_spans.push_back({x - kGap / 2, x + p.w + kGap / 2, it.symbol});
    };

    if (!m_scrolling) {
        // Spread across the strip, first at the left, last at the right.
        double x = parts.size() > 1 ? kPad : (w - total) / 2.0;
        const double gap = parts.size() > 1 ? fit_gap : 0;
        for (std::size_t i = 0; i < parts.size(); ++i) {
            draw_item(parts[i], m_items[i], x);
            x += parts[i].w + gap;
        }
        return;
    }

    // Scrolling: lay laps end to end from -offset until past the right edge.
    double x = -m_offset;
    while (x < w) {
        for (std::size_t i = 0; i < parts.size() && x < w; ++i) {
            if (x + parts[i].w > 0) draw_item(parts[i], m_items[i], x);
            x += parts[i].w + kGap;
        }
    }
}

}  // namespace stocks

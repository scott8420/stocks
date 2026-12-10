#pragma once
// Ticker -- the strip of markets across the top of the window. A DrawingArea:
// each item is "Dow  44,789.90  +1.25%" in white with the change in green or
// red. When the items fit they sit still, spread across the strip; when they
// don't, they scroll right-to-left forever (a frame-clock tick, ~40 px/s),
// pausing while the pointer is over the strip. Clicking an item emits its
// symbol (the Shell shows it).
#include <gtkmm/drawingarea.h>

#include <sigc++/signal.h>
#include <string>
#include <vector>

namespace stocks {

class Ticker : public Gtk::DrawingArea {
public:
    struct Item {
        std::string symbol;   // "^DJI"
        std::string label;    // "Dow"
        std::string price;    // "44,789.90"
        std::string change;   // "+1.25%"
        int         dir = 0;
    };

    Ticker();
    ~Ticker() override;
    void set_items(std::vector<Item> items);
    // true: always a moving marquee. false: still when the items fit, moving only when they don't.
    void set_scroll(bool always);
    sigc::signal<void(const std::string&)>& signal_activated() { return m_activated; }

private:
    void draw(const Cairo::RefPtr<Cairo::Context>& cr, int w, int h);
    bool on_tick(const Glib::RefPtr<Gdk::FrameClock>& clock);
    std::string hit(double x) const;

    std::vector<Item> m_items;
    double  m_total = 0;             // one lap, with gaps
    double  m_offset = 0;            // scroll position
    gint64  m_last_us = 0;
    bool    m_hover = false;
    bool    m_scrolling = false;
    bool    m_always = true;
    guint   m_tick_id = 0;
    sigc::signal<void(const std::string&)> m_activated;
    // Where each item was drawn last frame: [x0, x1) -> symbol.
    struct Span { double x0, x1; std::string symbol; };
    std::vector<Span> m_spans;
};

}  // namespace stocks

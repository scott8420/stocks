#pragma once
// Chart -- the big price chart. A Gtk::DrawingArea painted with Cairo: a
// gradient-filled line (green up, red down), round gridlines with prices on
// the right, times along the bottom, the previous close as a dashed line on
// 1D, and a crosshair that reads the price and time under the pointer.
//
// Points are spaced by INDEX, not by time, so nights and weekends don't open
// gaps in the line (the usual stocks-app choice). All text comes from
// model/Format.
#include "model/Quote.hpp"

#include <gtkmm/drawingarea.h>

namespace stocks {

class Chart : public Gtk::DrawingArea {
public:
    Chart();
    ~Chart() override;

    // `baseline`: the previous close (1D), else NaN. `dir`: -1 / 0 / +1.
    void set_data(const model::Series& s, model::Range r, double baseline, int dir);
    void clear(const std::string& message);   // "Loading..." / an error

private:
    void draw(const Cairo::RefPtr<Cairo::Context>& cr, int w, int h);
    std::string time_label(long long t, bool hover) const;

    std::vector<long long> m_t;
    std::vector<double>    m_c;
    double       m_base = model::kNaN;
    int          m_dir = 0;
    int          m_off = 0;
    model::Range m_range = model::Range::D1;
    std::string  m_message;
    double       m_hover_x = -1;   // pointer x, or -1
};

}  // namespace stocks

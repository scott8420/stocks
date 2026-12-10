#pragma once
// Sparkline -- the small day line on each watchlist row, with the previous
// close dashed behind it. Green above it, red below.
#include <gtkmm/drawingarea.h>

#include <vector>

namespace stocks {

class Sparkline : public Gtk::DrawingArea {
public:
    Sparkline();
    void set(std::vector<double> closes, double baseline, int dir);

private:
    void draw(const Cairo::RefPtr<Cairo::Context>& cr, int w, int h);
    std::vector<double> m_c;
    double m_base = 0;
    int    m_dir = 0;
};

}  // namespace stocks

#include "Shell.hpp"
#include "AboutWindow.hpp"
#include "Chart.hpp"
#include "Log.hpp"
#include "Registry.hpp"
#include "ShortcutsDialog.hpp"

#include <glibmm/miscutils.h>

// Shell.cpp -- GLUE: the ctor (names every member widget) and build_ui (the
// ordered construct -> bind -> load -> first paint pass).

namespace stocks {

Shell::Shell(bool demo)
    : m_quotes(demo),
      m_refresh_button("shell.header.refresh"),
      m_menu_button("shell.header.menu"),
      m_body("shell.body", Gtk::Orientation::HORIZONTAL),
      m_sidebar("shell.sidebar", Gtk::Orientation::VERTICAL),
      m_brand("shell.sidebar.brand"),
      m_brand_date("shell.sidebar.date"),
      m_entry("shell.sidebar.entry"),
      m_entry_error("shell.sidebar.entry-error"),
      m_list_scroll("shell.sidebar.scroll"),
      m_list("shell.sidebar.list"),
      m_foot("shell.sidebar.foot", Gtk::Orientation::HORIZONTAL),
      m_remove_button("shell.sidebar.remove"),
      m_up_button("shell.sidebar.up"),
      m_down_button("shell.sidebar.down"),
      m_status("shell.sidebar.status"),
      m_detail_stack("shell.detail"),
      m_empty_page("shell.detail.empty", Gtk::Orientation::VERTICAL),
      m_quote_scroll("shell.detail.scroll"),
      m_quote_page("shell.detail.quote", Gtk::Orientation::VERTICAL),
      m_d_symbol("shell.detail.symbol"),
      m_d_name("shell.detail.name"),
      m_d_price("shell.detail.price"),
      m_d_change("shell.detail.change"),
      m_d_asof("shell.detail.asof"),
      m_range_bar("shell.detail.ranges", Gtk::Orientation::HORIZONTAL),
      m_chart_caption("shell.detail.chart-caption"),
      m_chart_card("shell.detail.chart-card", Gtk::Orientation::VERTICAL),
      m_stats("shell.detail.stats") {
    set_name("shell");
    registry::add("shell", this);
    m_saved_path = Glib::build_filename(Glib::get_user_config_dir(), "stocks", "watchlist.json");
}

Shell::~Shell() {
    m_timer.disconnect();
    registry::remove(this);
}

void Shell::build_ui() {
    build_shell();
    bind_actions();

    // The saved list (or the defaults on a first run). A load is not a user
    // choice: it is not a step, and says so with the Loading scope.
    const model::Saved saved = model::load_saved(m_saved_path);
    m_range  = model::range_from_label(saved.range).value_or(model::Range::D1);
    m_points = saved.show_points;
    {
        model::Watchlist::Loading load(m_watch);
        const auto& syms = saved.fresh ? model::default_symbols() : saved.symbols;
        double pos = 1;
        for (const auto& s : syms) m_watch.put(s, model::Watch{pos++});
    }
    if (auto lg = log::get(log::Area::Store))
        lg->info("{} symbol(s) from {}", m_watch.count(),
                 saved.fresh ? "the defaults" : m_saved_path);
    if (saved.fresh) save();

    repaint_list();
    const auto syms = m_watch.symbols();
    select(syms.empty() ? std::string{} : syms.front());
    refresh_all();
    update_undo_ui();
}

}  // namespace stocks

# Stocks

A colourful stock tracker for GNOME. A watchlist on the left (prices, the day's
change as a green or red pill, a sparkline), and on the right a big chart you
can hover, from one day to five years, with the day's stats underneath. The
window's glow turns green or red with the symbol you're looking at.

Written in C++23 with gtkmm 4, seeded from Cairn.

## Build and run

From this folder:

```
./build.sh
./build/stocks              # live quotes
./build/stocks --demo       # offline demo quotes (or STOCKS_DEMO=1)
./build/stocks_selftest     # the headless model tests
./install.sh                # app grid entry + icons, all under ~/.local
./install.sh --uninstall
```

Deps, Fedora: `sudo dnf install gtkmm4.0-devel spdlog-devel libsoup3-devel cmake gcc-c++`
Deps, Ubuntu/Debian: `sudo apt install libgtkmm-4.0-dev libspdlog-dev libsoup-3.0-dev cmake g++`

The icons are SVG, so GTK needs the gdk-pixbuf SVG loader (`librsvg2` on
Fedora, installed with GNOME).

## Using it

- **Add** a symbol: type it in the box and press Enter (`AAPL`, `^GSPC`,
  `BTC-USD`, `EURUSD=X`). It is checked first; an unknown symbol isn't added.
- **Remove**: select it and press Delete, or the minus button.
- **Reorder**: Alt+Up / Alt+Down, or the arrows.
- **Undo** any of those with Ctrl+Z (redo: Ctrl+Shift+Z).
- **Percent or points**: click any change pill.
- **Range**: the buttons above the chart, or Ctrl+1 .. Ctrl+7.
- Quotes refresh every minute; Ctrl+R or F5 refreshes now.

The watchlist lives in `~/.config/stocks/watchlist.json`.

## Where the quotes come from

Yahoo Finance's public chart endpoint (`query1.finance.yahoo.com/v8/finance/chart`),
no key or account. It is unofficial and prices may be delayed; if Yahoo
changes it, `src/model/Quote.cpp` (`parse_chart`) is the one place to follow.
Not investment advice.

## Layout

| Where | What |
|---|---|
| `include/model/`, `src/model/` | GTK-free: the Yahoo parser, the watchlist + its undoable verbs, formatting, demo quotes, the shortcut list. Built as `stocks_model`, tested by `stocks_selftest`. |
| `include/Shell.hpp` + `src/Shell_{zones,bindings,handlers,helpers}.cpp` | The window, split by category. The header is the index. |
| `src/QuoteService.cpp` | The network (libsoup 3, async on the main loop). |
| `src/Chart.cpp`, `src/Sparkline.cpp` | Cairo drawing. |
| `resources/look.css` | The skin, compiled into the binary with the icons. |
| `data/` | Desktop entry, D-Bus service, AppStream file. |

## License

MIT. See `LICENSE`.

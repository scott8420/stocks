# Stocks

A colourful stock tracker for GNOME. The big markets ticking across the top,
a watchlist on the left (prices, the day's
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
./install.sh                # app grid entry, icons, the quick-settings tile; all under ~/.local
./install.sh --no-tile      # the same without the tile
./install.sh --uninstall
node tools/test_tile_lib.mjs   # the tile's JS helpers (after stocks_selftest)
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
- **The ticker** across the top shows the Dow, Nasdaq, S&P 500 and Russell
  2000. Click one to see its chart (and add it to the watchlist from there).
- **Preferences** (Ctrl+comma): how often quotes refresh (off, 15 s .. 15 min),
  the ticker on or off, scrolling or still, and which markets it shows.
- Ctrl+R or F5 refreshes now. **About** (F1) has Credits and Acknowledgments.

The watchlist and preferences live in `~/.config/stocks/watchlist.json`.

## The quick-settings tile

`./install.sh` also installs a GNOME Shell tile (GNOME 45 to 50). Log out and back in
once after the first install. The tile's subtitle shows the first two ticker
markets ("Dow +0.42% · Nasdaq −0.31%"); its arrow opens a menu with every
ticker market, price and change, and how old the numbers are; clicking the
tile opens Stocks.

The tile does no fetching. Stocks writes the ticker's numbers to
`~/.cache/stocks/ticker.json` whenever it refreshes, and the tile watches that
file, so with Stocks closed the tile shows the last numbers and their age.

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
| `src/Chart.cpp`, `src/Sparkline.cpp`, `src/Ticker.cpp` | Cairo drawing. |
| `src/PreferencesDialog.cpp`, `src/AboutWindow.cpp` | Preferences (live-applied) and About (three tabs). |
| `resources/look.css` | The skin, compiled into the binary with the icons. |
| `data/` | Desktop entry, D-Bus service, AppStream file. |
| `extension/stocks-tile@scott8420.github.io/` | The quick-settings tile (GJS). Pure helpers in `lib.js`, tested by `tools/test_tile_lib.mjs`. |

## License

MIT. See `LICENSE`.

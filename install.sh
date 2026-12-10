#!/usr/bin/env bash
# -----------------------------------------------------------------------------
# install.sh -- install Stocks for this user. No root; all under ~/.local.
#
#   ~/.local/lib/stocks/stocks     the binary
#   ~/.local/bin/stocks            a link to it
#   ~/.local/share/applications/   the desktop entry (app grid)
#   ~/.local/share/dbus-1/services the D-Bus service (DBusActivatable)
#   ~/.local/share/icons/hicolor/  the colour icon + the symbolic one
#   ~/.local/share/metainfo/       the AppStream file
#
# Builds first (./build.sh is incremental). Re-run after pulling changes.
# ./install.sh --uninstall takes it all out. Your watchlist stays
# (~/.config/stocks/watchlist.json).
# -----------------------------------------------------------------------------
set -e
cd "$(dirname "${BASH_SOURCE[0]}")"

APP_ID="io.github.scott8420.Stocks"
LIB="$HOME/.local/lib/stocks"
BIN="$HOME/.local/bin"
DATA="${XDG_DATA_HOME:-$HOME/.local/share}"
APPS="$DATA/applications"
ICONS="$DATA/icons/hicolor/scalable/apps"
SYMBOLIC="$DATA/icons/hicolor/symbolic/apps"
SERVICES="$DATA/dbus-1/services"
META="$DATA/metainfo"

if [ "${1:-}" = "--uninstall" ]; then
    rm -f "$APPS/$APP_ID.desktop" "$ICONS/$APP_ID.svg" "$SYMBOLIC/$APP_ID-symbolic.svg" \
          "$SERVICES/$APP_ID.service" "$META/$APP_ID.metainfo.xml" "$BIN/stocks"
    rm -rf "$LIB"
    command -v update-desktop-database >/dev/null && update-desktop-database "$APPS" || true
    echo "Stocks uninstalled. Kept: ~/.config/stocks (your watchlist)."
    exit 0
fi

./build.sh
[ -f build/stocks ] || { echo "Missing build/stocks after the build." >&2; exit 1; }

mkdir -p "$LIB" "$BIN" "$APPS" "$ICONS" "$SYMBOLIC" "$SERVICES" "$META"
# Copy beside, then rename: a running Stocks keeps its old file.
install -m 755 build/stocks "$LIB/.stocks.new" && mv -f "$LIB/.stocks.new" "$LIB/stocks"
ln -sfn "$LIB/stocks" "$BIN/stocks"

sed "s|@EXEC@|$LIB/stocks|g" "data/$APP_ID.desktop.in" > "$APPS/$APP_ID.desktop"
sed "s|@EXEC@|$LIB/stocks|g" "data/$APP_ID.service.in" > "$SERVICES/$APP_ID.service"
cp "resources/icons/scalable/apps/$APP_ID.svg" "$ICONS/$APP_ID.svg"
cp "resources/icons/scalable/apps/$APP_ID-symbolic.svg" "$SYMBOLIC/$APP_ID-symbolic.svg"
cp "data/$APP_ID.metainfo.xml" "$META/$APP_ID.metainfo.xml"

command -v update-desktop-database >/dev/null && update-desktop-database "$APPS" || true
command -v gtk4-update-icon-cache  >/dev/null && gtk4-update-icon-cache -qtf "$DATA/icons/hicolor" || true

echo ""
echo "Installed Stocks: $LIB/stocks (linked from $BIN/stocks)."
echo "It is in the app grid now. Try:  stocks --demo"
case ":$PATH:" in *":$BIN:"*) ;; *) echo "Note: $BIN is not on your PATH." ;; esac

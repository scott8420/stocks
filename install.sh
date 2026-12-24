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
#   ~/.local/share/gnome-shell/extensions/stocks-tile@scott8420.github.io
#                                  the quick-settings tile (enabled at login)
#
# ./install.sh --release  build an optimised copy in build-release/, install that
# ./install.sh --no-tile skips the tile.
#
# Builds first (./build.sh is incremental). Re-run after pulling changes.
# ./install.sh --uninstall takes it all out. Your watchlist stays
# (~/.config/stocks/watchlist.json).
# -----------------------------------------------------------------------------
set -e
cd "$(dirname "${BASH_SOURCE[0]}")"

# --release (see above) may go anywhere on the line: note it, drop it from the
# options the rest of this script reads.
RELEASE=0
BUILD_TREE=build
rel_args=()
for a in "$@"; do
    if [ "$a" = --release ]; then RELEASE=1; BUILD_TREE=build-release; else rel_args+=("$a"); fi
done
set -- ${rel_args[@]+"${rel_args[@]}"}

# A build-release/ made in another folder (the project moved) makes CMake refuse.
# It is only a build folder: start it fresh.
if [ "$RELEASE" = 1 ] && [ -f build-release/CMakeCache.txt ]; then
    was="$(sed -n 's/^CMAKE_HOME_DIRECTORY:INTERNAL=//p' build-release/CMakeCache.txt)"
    if [ "$(realpath -m "$was")" != "$(realpath .)" ]; then
        echo "build-release/ was made for $was -- starting it fresh"
        rm -rf build-release
    fi
fi

APP_ID="io.github.scott8420.Stocks"
LIB="$HOME/.local/lib/stocks"
BIN="$HOME/.local/bin"
DATA="${XDG_DATA_HOME:-$HOME/.local/share}"
APPS="$DATA/applications"
ICONS="$DATA/icons/hicolor/scalable/apps"
SYMBOLIC="$DATA/icons/hicolor/symbolic/apps"
SERVICES="$DATA/dbus-1/services"
META="$DATA/metainfo"
UUID="stocks-tile@scott8420.github.io"
TILE="$DATA/gnome-shell/extensions/$UUID"

if [ "${1:-}" = "--uninstall" ]; then
    command -v gnome-extensions >/dev/null && gnome-extensions disable "$UUID" 2>/dev/null || true
    rm -rf "$TILE"
    rm -f "$APPS/$APP_ID.desktop" "$ICONS/$APP_ID.svg" "$SYMBOLIC/$APP_ID-symbolic.svg" \
          "$SERVICES/$APP_ID.service" "$META/$APP_ID.metainfo.xml" "$BIN/stocks"
    rm -rf "$LIB"
    command -v update-desktop-database >/dev/null && update-desktop-database "$APPS" || true
    echo "Stocks uninstalled. Kept: ~/.config/stocks (your watchlist)."
    echo "Log out and in to clear the tile from quick settings."
    exit 0
fi

if [ "$RELEASE" = 1 ]; then
    [ "${SKIP_DEPS:-0}" = 1 ] || ./build.sh --deps
    cmake -S . -B build-release -DCMAKE_BUILD_TYPE=Release
    cmake --build build-release --target stocks -j"$(nproc)"
else
    ./build.sh
fi
[ -f $BUILD_TREE/stocks ] || { echo "Missing $BUILD_TREE/stocks after the build." >&2; exit 1; }

mkdir -p "$LIB" "$BIN" "$APPS" "$ICONS" "$SYMBOLIC" "$SERVICES" "$META"
# Copy beside, then rename: a running Stocks keeps its old file.
install -m 755 $BUILD_TREE/stocks "$LIB/.stocks.new" && mv -f "$LIB/.stocks.new" "$LIB/stocks"
ln -sfn "$LIB/stocks" "$BIN/stocks"

sed "s|@EXEC@|$LIB/stocks|g" "data/$APP_ID.desktop.in" > "$APPS/$APP_ID.desktop"
sed "s|@EXEC@|$LIB/stocks|g" "data/$APP_ID.service.in" > "$SERVICES/$APP_ID.service"
cp "resources/icons/scalable/apps/$APP_ID.svg" "$ICONS/$APP_ID.svg"
cp "resources/icons/scalable/apps/$APP_ID-symbolic.svg" "$SYMBOLIC/$APP_ID-symbolic.svg"
cp "data/$APP_ID.metainfo.xml" "$META/$APP_ID.metainfo.xml"

command -v update-desktop-database >/dev/null && update-desktop-database "$APPS" || true
# Refresh the icon cache, or the shell keeps drawing the previous icon.
touch "$DATA/icons/hicolor"
if   command -v gtk4-update-icon-cache >/dev/null; then gtk4-update-icon-cache -qtf "$DATA/icons/hicolor" || true
elif command -v gtk-update-icon-cache  >/dev/null; then gtk-update-icon-cache  -qtf "$DATA/icons/hicolor" || true
fi

# -- the tile -------------------------------------------------------------------
# Enabled through gsettings, not `gnome-extensions enable`: on Wayland the shell
# doesn't know a brand-new extension until the next login, and the CLI refuses
# one it doesn't know. The key is what the shell reads at login (Cairn's way).
TILE_NEW=0
if [ "${1:-}" != "--no-tile" ]; then
    [ -d "$TILE" ] || TILE_NEW=1
    mkdir -p "$TILE/icons"
    cp -r "extension/$UUID/." "$TILE/"
    cp "resources/icons/scalable/apps/$APP_ID-symbolic.svg" "$TILE/icons/"
    if command -v gsettings >/dev/null && gsettings list-schemas 2>/dev/null | grep -qx org.gnome.shell; then
        cur="$(gsettings get org.gnome.shell enabled-extensions)"
        case "$cur" in
            *"'$UUID'"*) ;;
            "@as []"|"[]") gsettings set org.gnome.shell enabled-extensions "['$UUID']" ;;
            *) gsettings set org.gnome.shell enabled-extensions "${cur%]}, '$UUID']" ;;
        esac
    fi
fi

echo ""
echo "Installed Stocks: $LIB/stocks (linked from $BIN/stocks)."
echo "It is in the app grid now. Try:  stocks --demo"
if [ "${1:-}" != "--no-tile" ]; then
    if [ "$TILE_NEW" = "1" ]; then
        echo "The Stocks tile: log out and back in, then it is in quick settings."
    else
        echo "The Stocks tile was updated: log out and back in to load the new code."
    fi
fi
case ":$PATH:" in *":$BIN:"*) ;; *) echo "Note: $BIN is not on your PATH." ;; esac

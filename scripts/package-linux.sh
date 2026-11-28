#!/usr/bin/env bash
# ============================================================================
# Package LiteTools for Linux as an AppImage.
#
# Prerequisites:
#   - build output exists: LiteTools_x64/LiteTools
#   - linuxdeploy and linuxdeploy-plugin-qt are on PATH
#     (or set LINUXDEPLOY / LINUXDEPLOY_PLUGIN_QT to absolute paths)
#   - QMAKE may be exported if qmake is not on PATH
#
# Output:
#   dist/LiteTools-<version>-x86_64.AppImage
# ============================================================================
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BIN="$ROOT/LiteTools_x64/LiteTools"
VERSION_FILE="$ROOT/LiteTools/src/core/version.h"
DIST="$ROOT/dist"
APPDIR="$DIST/AppDir"

die() { echo "error: $*" >&2; exit 1; }

[ -x "$BIN" ] || die "binary not found or not executable: $BIN (build first)"
[ -f "$VERSION_FILE" ] || die "version file not found: $VERSION_FILE"

VERSION="$(sed -n 's/.*LT_VERSION_STRING[[:space:]]*"\([^"]*\)".*/\1/p' "$VERSION_FILE" | head -n1)"
[ -n "$VERSION" ] || die "cannot parse LT_VERSION_STRING"

LINUXDEPLOY="${LINUXDEPLOY:-linuxdeploy}"
PLUGIN_QT="${LINUXDEPLOY_PLUGIN_QT:-linuxdeploy-plugin-qt}"

command -v "$LINUXDEPLOY" >/dev/null 2>&1 || die "linuxdeploy not found (PATH or LINUXDEPLOY)"
command -v "$PLUGIN_QT" >/dev/null 2>&1 || die "linuxdeploy-plugin-qt not found (PATH or LINUXDEPLOY_PLUGIN_QT)"

if [ -z "${QMAKE:-}" ]; then
    if command -v qmake >/dev/null 2>&1; then
        export QMAKE="$(command -v qmake)"
    else
        echo "warning: QMAKE is not set; linuxdeploy-plugin-qt may fail to find Qt" >&2
    fi
fi

rm -rf "$APPDIR"
mkdir -p "$APPDIR/usr/bin" \
         "$APPDIR/usr/share/applications" \
         "$APPDIR/usr/share/icons/hicolor/scalable/apps"

cp "$BIN" "$APPDIR/usr/bin/LiteTools"

if [ -d "$ROOT/LiteTools_x64/plugins" ]; then
    cp -R "$ROOT/LiteTools_x64/plugins" "$APPDIR/usr/bin/plugins"
    PLUGIN_COUNT="$(find "$APPDIR/usr/bin/plugins" -maxdepth 1 -type f \( -name '*.so' -o -name '*.dll' \) | wc -l)"
    echo "plugins     : $PLUGIN_COUNT"
else
    echo "warning: no plugins directory to package" >&2
fi

cp "$ROOT/packaging/linux/litetools.desktop" \
   "$APPDIR/usr/share/applications/litetools.desktop"
cp "$ROOT/LiteTools/resources/icons/app.svg" \
   "$APPDIR/usr/share/icons/hicolor/scalable/apps/litetools.svg"

echo "version     : $VERSION"
echo "linuxdeploy : $(command -v "$LINUXDEPLOY")"
echo "plugin-qt   : $(command -v "$PLUGIN_QT")"
echo "appdir      : $APPDIR"

(
    cd "$DIST"
    "$LINUXDEPLOY" \
        --appdir "$APPDIR" \
        --desktop-file "$APPDIR/usr/share/applications/litetools.desktop" \
        --icon-file "$APPDIR/usr/share/icons/hicolor/scalable/apps/litetools.svg" \
        --plugin qt \
        --output appimage
)

# linuxdeploy names the result after the desktop Name / icon; normalize it
shopt -s nullglob
for candidate in "$DIST"/*.AppImage; do
    base="$(basename "$candidate")"
    if [ "$base" != "LiteTools-$VERSION-x86_64.AppImage" ]; then
        mv -f "$candidate" "$DIST/LiteTools-$VERSION-x86_64.AppImage"
    fi
    break
done

[ -f "$DIST/LiteTools-$VERSION-x86_64.AppImage" ] \
    || die "AppImage was not produced (check linuxdeploy output above)"

echo
echo "AppImage ready: $DIST/LiteTools-$VERSION-x86_64.AppImage"

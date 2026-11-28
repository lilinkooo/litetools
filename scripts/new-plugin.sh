#!/usr/bin/env bash
# ============================================================================
# Create a new LiteTools plugin from templates/plugin-template.
#
# Usage:
#   ./scripts/new-plugin.sh my-tool
#   ./scripts/new-plugin.sh my-tool com.example.mytool "My Tool"
#
# The script copies the template into LiteTools/plugins/<name>, replaces the
# placeholders, renames the files and registers the plugin in
# LiteTools/plugins/plugins.pro.
# ============================================================================
set -euo pipefail

NAME="${1:-}"
ID="${2:-}"
TITLE="${3:-}"

usage() {
    echo "Usage: $0 <name> [plugin-id] [title]" >&2
    echo "  name : lowercase letters, digits and hyphen, e.g. my-tool" >&2
    exit 2
}

if [ -z "$NAME" ]; then
    usage
fi

if ! printf '%s' "$NAME" | grep -Eq '^[a-z][a-z0-9-]*$'; then
    echo "error: name must match ^[a-z][a-z0-9-]*$" >&2
    exit 1
fi

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
TEMPLATE_DIR="$ROOT/templates/plugin-template"
PLUGIN_ROOT="$ROOT/LiteTools/plugins"
TARGET_DIR="$PLUGIN_ROOT/$NAME"

[ -d "$TEMPLATE_DIR" ] || { echo "error: template not found: $TEMPLATE_DIR" >&2; exit 1; }
[ -d "$PLUGIN_ROOT" ] || { echo "error: plugin root not found: $PLUGIN_ROOT" >&2; exit 1; }
[ ! -e "$TARGET_DIR" ] || { echo "error: target already exists: $TARGET_DIR" >&2; exit 1; }

if [ -z "$ID" ]; then
    ID="com.litetools.$(printf '%s' "$NAME" | tr -d '-')"
fi
if [ -z "$TITLE" ]; then
    TITLE="$NAME"
fi

case "$TITLE" in
    *'|'*|*'&'*)
        echo "error: title must not contain '|' or '&' (sed replacement limitation)" >&2
        exit 1
        ;;
esac

CLASS_BASE="$(printf '%s' "$NAME" | awk -F- '{ out=""; for (i=1;i<=NF;i++) out = out toupper(substr($i,1,1)) substr($i,2); print out }')"
CLASS_NAME="${CLASS_BASE}Plugin"
GUARD="$(printf '%s' "$NAME" | tr '[:lower:]-' '[:upper:]_')_PLUGIN_H"
PAGE_ID="${NAME}.home"

cp -R "$TEMPLATE_DIR" "$TARGET_DIR"

mv "$TARGET_DIR/plugin.pro.in"        "$TARGET_DIR/${NAME}.pro"
mv "$TARGET_DIR/plugin_plugin.h.in"   "$TARGET_DIR/${NAME}_plugin.h"
mv "$TARGET_DIR/plugin_plugin.cpp.in" "$TARGET_DIR/${NAME}_plugin.cpp"
mv "$TARGET_DIR/plugin.qrc.in"        "$TARGET_DIR/${NAME}.qrc"
mv "$TARGET_DIR/README.md.in"         "$TARGET_DIR/README.md"
mv "$TARGET_DIR/metadata.json.in"     "$TARGET_DIR/metadata.json"

find "$TARGET_DIR" -type f -print0 | while IFS= read -r -d '' file; do
    sed -i \
        -e "s|__PLUGIN_NAME__|${NAME}|g" \
        -e "s|__PLUGIN_CLASS__|${CLASS_NAME}|g" \
        -e "s|__PLUGIN_GUARD__|${GUARD}|g" \
        -e "s|__PLUGIN_ID__|${ID}|g" \
        -e "s|__PLUGIN_TITLE__|${TITLE}|g" \
        -e "s|__PAGE_ID__|${PAGE_ID}|g" \
        -e "s|__PAGE_TITLE__|${TITLE}|g" \
        -e "s|__PLUGIN_DESCRIPTION__|Generated from the LiteTools plugin template|g" \
        "$file"
done

PRO_FILE="$PLUGIN_ROOT/plugins.pro"
if grep -Eq "^SUBDIRS.*[[:space:]]${NAME}([[:space:]]|$)" "$PRO_FILE"; then
    :
elif grep -Eq '^SUBDIRS' "$PRO_FILE"; then
    sed -i -E "s/^(SUBDIRS[[:space:]]*\+=[^\n]*)$/\1 ${NAME}/" "$PRO_FILE"
else
    printf '\nSUBDIRS += %s\n' "$NAME" >> "$PRO_FILE"
fi

echo "Plugin created: $TARGET_DIR"
echo "  class : $CLASS_NAME"
echo "  id    : $ID"
echo "  page  : $PAGE_ID"
echo "Next: run qmake, build, then enable the plugin in the app."

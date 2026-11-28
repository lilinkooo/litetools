#!/usr/bin/env bash
# ============================================================================
# 构建 LiteTools（Linux）
#
# 工程：<repo>/LiteTools/LiteTools.pro
# 影子构建：<repo>/build/linux-<config>/
# 产物：<repo>/LiteTools_x64/
#
# 用法：./scripts/build.sh [Release|Debug]
# ============================================================================
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
CONFIG="${1:-Release}"

PRO_FILE="$ROOT/LiteTools/LiteTools.pro"
BIN_DIR="$ROOT/LiteTools_x64"

case "$CONFIG" in
    [Rr]elease) QMAKE_CONFIG=release ;;
    [Dd]ebug)   QMAKE_CONFIG=debug   ;;
    *)
        echo "用法: $0 [Release|Debug]" >&2
        exit 2
        ;;
esac

if [ ! -f "$PRO_FILE" ]; then
    echo "未找到工程文件：$PRO_FILE" >&2
    exit 1
fi

QMAKE="${QMAKE:-qmake}"
if ! command -v "$QMAKE" >/dev/null 2>&1; then
    echo "未找到 qmake。请安装 Qt 5.14.2 开发包，或用 QMAKE 环境变量指定路径。" >&2
    exit 1
fi

BUILD_DIR="$ROOT/build/linux-${QMAKE_CONFIG}"
mkdir -p "$BIN_DIR" "$BUILD_DIR"

echo "工程     : $PRO_FILE"
echo "qmake    : $(command -v "$QMAKE")"
echo "配置     : $CONFIG"
echo "构建目录 : $BUILD_DIR"
echo "产物目录 : $BIN_DIR"

cd "$BUILD_DIR"
"$QMAKE" "$PRO_FILE" "CONFIG+=$QMAKE_CONFIG"

JOBS="$(nproc 2>/dev/null || echo 4)"
make -j"$JOBS"

echo
echo "构建完成，产物目录：$BIN_DIR"

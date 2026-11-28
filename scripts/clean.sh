#!/usr/bin/env bash
# ============================================================================
# 清理 LiteTools 的构建产物（build/ 与 LiteTools_x64/）。
# 只删除仓库根下的这两个目录，不触碰源码（LiteTools/）、docs 与 scripts。
# ============================================================================
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
ROOT="$(cd "$ROOT" && pwd -P)"

if [ -z "$ROOT" ] || [ "$ROOT" = "/" ]; then
    echo "拒绝清理：仓库根路径异常（$ROOT）" >&2
    exit 1
fi

for name in build LiteTools_x64; do
    target="$ROOT/$name"
    if [ ! -e "$target" ]; then
        echo "跳过（不存在）：$target"
        continue
    fi

    resolved="$(cd "$target" && pwd -P)"
    case "$resolved" in
        "$ROOT"/*) ;;
        *)
            echo "拒绝清理越界路径：$resolved" >&2
            exit 1
            ;;
    esac

    rm -rf -- "$resolved"
    echo "已删除：$resolved"
done

echo "清理完成。"

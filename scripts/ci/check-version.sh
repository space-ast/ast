#!/usr/bin/env bash
#
# 检查 xmake.lua、xmake.sh、doxyfile、VERSION.txt 里声明的工程版本号，与 include/AstConfig.h 的 AST_VERSION 宏是否一致。
#
#   check-version.sh [--staged]
#
#   --staged  改读暂存区（git show :<file>）而不是工作区，给 pre-commit 钩子用，获取将会被提交的内容
#
# 退出码：0 一致 · 1 不一致或解析失败 · 2 用法错误

set -euo pipefail

root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/../.." && pwd -P)"

staged=false
case "${1:-}" in
    --staged) staged=true ;;
    "")       ;;
    *)        echo "unknown option: $1" >&2; exit 2 ;;
esac

if "${staged}"; then
    # 文件不在暂存区时（比如还没 add）按空内容处理，下面自然报「解析不到」
    file_content() { git -C "${root}" show ":$1" 2>/dev/null || true; }
    source_desc="暂存区"
else
    file_content() { cat "${root}/$1"; }
    source_desc="工作区"
fi

# xmake.lua 里是 `set_version("0.3.1", {...})`
version_in_lua() {
    file_content xmake.lua \
        | sed -n 's/^[[:space:]]*set_version[[:space:]]*("\([0-9][0-9A-Za-z.+-]*\)".*/\1/p' \
        | head -n 1
}

# xmake.sh 里是 `set_version "0.3.1" "%Y%m%d"`
version_in_sh() {
    file_content xmake.sh \
        | sed -n 's/^[[:space:]]*set_version[[:space:]]*"\([0-9][0-9A-Za-z.+-]*\)".*/\1/p' \
        | head -n 1
}

# doxyfile 里是 `PROJECT_NUMBER = 0.3.1`（等号两侧空格可有可无，行尾注释不算）
version_in_doxyfile() {
    file_content doxyfile \
        | sed -n 's/^[[:space:]]*PROJECT_NUMBER[[:space:]]*=[[:space:]]*\([0-9][0-9A-Za-z.+-]*\)[[:space:]]*$/\1/p' \
        | head -n 1
}

# VERSION.txt 里只有一行裸版本号，便于脚本读取
version_in_txt() {
    file_content VERSION.txt \
        | sed -n 's/^[[:space:]]*\([0-9][0-9A-Za-z.+-]*\)[[:space:]]*$/\1/p' \
        | head -n 1
}

# include/AstConfig.h 由 xmake 从 AstConfig.h.in 生成，生成物签入仓库，
# 内容是 `#define AST_VERSION "0.3.1"`
version_in_config() {
    file_content include/AstConfig.h \
        | sed -n 's/^[[:space:]]*#define[[:space:]]*AST_VERSION[[:space:]]*"\([0-9][0-9A-Za-z.+-]*\)".*/\1/p' \
        | head -n 1
}

v_lua="$(version_in_lua)"
v_sh="$(version_in_sh)"
v_doxy="$(version_in_doxyfile)"
v_txt="$(version_in_txt)"
v_cfg="$(version_in_config)"

if [ -z "${v_lua}" ]; then
    echo "FAIL: ${source_desc}里的 xmake.lua 找不到 set_version(\"<x.y.z>\")" >&2
    exit 1
fi
if [ -z "${v_sh}" ]; then
    echo "FAIL: ${source_desc}里的 xmake.sh 找不到 set_version \"<x.y.z>\"" >&2
    exit 1
fi
if [ -z "${v_doxy}" ]; then
    echo "FAIL: ${source_desc}里的 doxyfile 找不到 PROJECT_NUMBER = <x.y.z>" >&2
    exit 1
fi
if [ -z "${v_txt}" ]; then
    echo "FAIL: ${source_desc}里的 VERSION.txt 找不到裸版本号 <x.y.z>" >&2
    exit 1
fi
if [ -z "${v_cfg}" ]; then
    echo "FAIL: ${source_desc}里的 include/AstConfig.h 找不到 #define AST_VERSION \"<x.y.z>\"" >&2
    echo "      该文件由 xmake 从 AstConfig.h.in 生成，跑一次 xmake 即可重新生成" >&2
    exit 1
fi

if [ "${v_lua}" != "${v_sh}" ] || [ "${v_lua}" != "${v_doxy}" ] \
    || [ "${v_lua}" != "${v_txt}" ] || [ "${v_lua}" != "${v_cfg}" ]; then
    echo "FAIL: 版本号不一致 —— xmake.lua=${v_lua}, xmake.sh=${v_sh}, doxyfile=${v_doxy}, VERSION.txt=${v_txt}, AstConfig.h=${v_cfg}" >&2
    echo "      改版本号时请一起改," >&2
    echo "      再跑一次 xmake 让 include/AstConfig.h 重新生成" >&2
    exit 1
fi

echo "OK: 版本号一致（${v_lua}，取自${source_desc}）"

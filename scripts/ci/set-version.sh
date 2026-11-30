#!/usr/bin/env bash
#
# 把工程版本号设为指定值，五个文件一起改：
#   xmake.lua / xmake.sh / doxyfile / VERSION.txt / include/AstConfig.h
#
#   scripts/ci/set-version.sh 0.7.0     # 直接给版本号
#   scripts/ci/set-version.sh           # 交互式输入
#
# 版本号格式：MAJOR.MINOR.ALTER[-PRERELEASE][+BUILD]，
# 例如 0.7.0、1.0.0-rc.1
#
# 用 perl -pi 原地改写：只替换版本号本身，缩进、注释、行尾（CRLF/LF）
# 都保持原样。改完跑一遍 scripts/ci/check-version.sh 校验。

set -euo pipefail

root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/../.." && pwd -P)"
cd "${root}"

version="${1:-}"
if [[ -z "${version}" ]]; then
    read -r -p "请输入新版本号（例如 0.7.0）: " version
fi

semver_re='^(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)(-((0|[1-9][0-9]*|[0-9]*[A-Za-z-][0-9A-Za-z-]*)(\.(0|[1-9][0-9]*|[0-9]*[A-Za-z-][0-9A-Za-z-]*))*))?(\+([0-9A-Za-z-]+(\.[0-9A-Za-z-]+)*))?$'
if ! [[ "${version}" =~ ${semver_re} ]]; then
    echo "版本号不合法: ${version}" >&2
    echo "期望 MAJOR.MINOR.ALTER[-PRERELEASE][+BUILD]，例如 0.7.0、1.0.0-rc.1" >&2
    exit 1
fi

# 拆出 AstConfig.h 需要的分量；+BUILD 不参与
base="${version%%+*}"
if [[ "${base}" == *-* ]]; then
    pre="${base#*-}"
    core="${base%%-*}"
else
    pre="0"
    core="${base}"
fi
IFS=. read -r major minor alter <<< "${core}"

export NEW_VERSION="${version}" V_MAJOR="${major}" V_MINOR="${minor}" V_ALTER="${alter}" V_PRE="${pre}"

perl -pi -e 's/^(\s*set_version\s*\(\s*")[0-9][0-9A-Za-z.+-]*/$1$ENV{NEW_VERSION}/' xmake.lua
perl -pi -e 's/^(\s*set_version\s+")[0-9][0-9A-Za-z.+-]*/$1$ENV{NEW_VERSION}/'    xmake.sh
perl -pi -e 's/^(\s*PROJECT_NUMBER\s*=\s*)[0-9][0-9A-Za-z.+-]*/$1$ENV{NEW_VERSION}/' doxyfile
# VERSION.txt 只有一行裸版本号，整体重写
printf '%s\n' "${version}" > VERSION.txt
perl -pi -e '
    s/^(\s*#define\s+AST_VERSION\s+")[^"]*/$1$ENV{NEW_VERSION}/;
    s/^(\s*#define\s+AST_VERSION_MAJOR\s+)\S+/$1$ENV{V_MAJOR}/;
    s/^(\s*#define\s+AST_VERSION_MINOR\s+)\S+/$1$ENV{V_MINOR}/;
    s/^(\s*#define\s+AST_VERSION_ALTER\s+)\S+/$1$ENV{V_ALTER}/;
    s/^(\s*#define\s+AST_VERSION_PRERELEASE\s+)\S+/$1$ENV{V_PRE}/;
' include/AstConfig.h

echo "已更新为 ${version}（MAJOR=${major} MINOR=${minor} ALTER=${alter} PRERELEASE=${pre}）"
bash scripts/ci/check-version.sh

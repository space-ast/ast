#!/usr/bin/env bash
#
# 在当前版本号上递增，并把新版本写回五处版本声明：
#   VERSION.txt / xmake.lua / xmake.sh / doxyfile / include/AstConfig.h
#
#   scripts/ci/bump-version.sh patch                 # 0.6.0-alpha.0 -> 0.6.1
#   scripts/ci/bump-version.sh minor                 # -> 0.7.0
#   scripts/ci/bump-version.sh major                 # -> 1.0.0
#   scripts/ci/bump-version.sh release               # 0.6.0-alpha.0 -> 0.6.0（转正式版）
#   scripts/ci/bump-version.sh prerelease            # 0.6.0-alpha.0 -> 0.6.0-alpha.1
#   scripts/ci/bump-version.sh preminor --pre beta   # -> 0.7.0-beta.0
#   scripts/ci/bump-version.sh prepatch --pre rc.3   # -> 0.6.1-rc.3
#   scripts/ci/bump-version.sh --set 0.8.0           # 直接指定，等同 set-version.sh
#   scripts/ci/bump-version.sh --derive              # 0.6.0-alpha.0 -> 0.6.0-29.g619eefa（git 派生）
#   scripts/ci/bump-version.sh --set "$(bash scripts/ci/derive-version.sh --verify)"  # 带选项的写法
#
# 当前版本取自 VERSION.txt（唯一事实来源），语义：
#   major/minor/patch      递增核心号，同时丢掉预发布，得到的是正式版
#   premajor/preminor/prepatch
#                          递增核心号，再挂上 -<标识>.0
#   prerelease             核心号不动，只把预发布最后一位数字标识加一；
#                          当前没有预发布时按 prepatch 处理
#   release                核心号不动，只去掉预发布
# --pre 只影响 pre* 与 prerelease：缺省沿用当前的预发布标识（如 alpha），
# 当前没有预发布时用 alpha。构建元数据 +BUILD 不写进声明，递增时丢弃。
#
# --derive 不按上面的规则递增，而是直接采用 scripts/ci/derive-version.sh 的输出，
# 即 <基准核心号>-<距最近 tag 的提交数>.g<短 SHA>（HEAD 正好在 tag 上时就是
# tag 版本），适合把开发构建固定成 git 派生版本。需要 derive-version.sh 的
# --base/--verify 等选项时自行组合，例如
#   scripts/ci/bump-version.sh --set "$(bash scripts/ci/derive-version.sh --verify)"
#
# 选项：
#   --set <版本号>   直接指定新版本，不再递增
#   --derive         使用 derive-version.sh 生成的 git 派生版本号
#   --pre <标识>     预发布标识，如 beta、rc.1（带计数器时原样使用）
#   -n, --dry-run    只打印将要得到的版本，不改文件
#   -h, --help       显示本帮助
#
# 改写交给 scripts/ci/set-version.sh（perl 原地替换，保留缩进与行尾），
# 它改完会自动跑 scripts/ci/check-version.sh 校验五处版本号一致。
#
# 退出码：0 成功 · 1 版本号非法或没有递增 · 2 用法错误
#         --derive 失败时透传 derive-version.sh 的退出码（2/3/4/5）

set -euo pipefail

# 预发布标识按 ASCII 比较，固定 C locale，避免不同机器 locale 影响结果
export LC_ALL=C

root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/../.." && pwd -P)"
cd "${root}"

usage() {
    cat <<'EOF'
用法: scripts/ci/bump-version.sh <类型> [选项]
      scripts/ci/bump-version.sh --set <版本号> [选项]
      scripts/ci/bump-version.sh --derive [选项]

类型（在 VERSION.txt 的当前版本上递增）:
  major        主版本加一，次版本与修订号归零，丢掉预发布
  minor        次版本加一，修订号归零，丢掉预发布
  patch        修订号加一，丢掉预发布
  premajor     主版本加一，再挂上 -<标识>.0
  preminor     次版本加一，再挂上 -<标识>.0
  prepatch     修订号加一，再挂上 -<标识>.0
  prerelease   只把预发布的数字标识加一（没有预发布时按 prepatch 处理）
  release      只去掉预发布，核心号不动（把当前预发布转成正式版）

选项:
  --set <版本号>   直接指定新版本，不再递增（等同 set-version.sh）
  --derive         改用 derive-version.sh 生成的 git 派生版本号
                   （<基准核心号>-<提交数>.g<短 SHA>，HEAD 在 tag 上时即 tag 版本）
  --pre <标识>     预发布标识，如 beta、rc.1（带计数器时原样使用）
  -n, --dry-run    只打印将要得到的版本，不改文件
  -h, --help       显示本帮助

需要 derive-version.sh 的选项（--base/--verify 等）时自行组合，例如
  scripts/ci/bump-version.sh --set "$(bash scripts/ci/derive-version.sh --verify)"

版本号格式：MAJOR.MINOR[.ALTER][-PRERELEASE][+BUILD]，例如 0.7.0、1.0.0-rc.1。
EOF
}

mode=""
set_version=""
pre_label=""
dry_run=false
derive_mode=false

while [ $# -gt 0 ]; do
    case "$1" in
        major|minor|patch|premajor|preminor|prepatch|prerelease|release)
            if [ -n "${mode}" ]; then
                echo "错误: 只能指定一个递增类型（已有 ${mode}）" >&2
                exit 2
            fi
            mode="$1"
            shift
            ;;
        --set)
            if [ $# -lt 2 ]; then
                echo "错误: --set 需要一个版本号" >&2
                exit 2
            fi
            set_version="$2"
            shift 2
            ;;
        --set=*)   set_version="${1#*=}"; shift ;;
        --derive)  derive_mode=true; shift ;;
        --pre)
            if [ $# -lt 2 ]; then
                echo "错误: --pre 需要一个标识" >&2
                exit 2
            fi
            pre_label="$2"
            shift 2
            ;;
        --pre=*)   pre_label="${1#*=}"; shift ;;
        -n|--dry-run) dry_run=true; shift ;;
        -h|--help) usage; exit 0 ;;
        *)
            echo "错误: 未知参数 $1" >&2
            usage >&2
            exit 2
            ;;
    esac
done

if [ "${derive_mode}" = true ] && { [ -n "${mode}" ] || [ -n "${set_version}" ] || [ -n "${pre_label}" ]; }; then
    echo "错误: --derive 不能与递增类型、--set 或 --pre 同时使用" >&2
    exit 2
fi
if [ -n "${set_version}" ] && [ -n "${mode}" ]; then
    echo "错误: --set 与递增类型不能同时使用" >&2
    exit 2
fi
if [ -n "${set_version}" ] && [ -n "${pre_label}" ]; then
    echo "错误: --set 与 --pre 不能同时使用（--set 直接给出完整版本号）" >&2
    exit 2
fi
if [ -z "${set_version}" ] && [ -z "${mode}" ] && [ "${derive_mode}" = false ]; then
    echo "错误: 需要指定递增类型或 --set" >&2
    usage >&2
    exit 2
fi

semver_re='^[0-9]+\.[0-9]+(\.[0-9]+)?([-+][0-9A-Za-z.+-]+)?$'

if [ ! -f VERSION.txt ]; then
    echo "错误: 仓库根目录下找不到 VERSION.txt" >&2
    exit 1
fi
# VERSION.txt 只有一行裸版本号，去掉空白后使用
current="$(sed -n '1{s/[[:space:]]//g;p;q}' VERSION.txt)"
if ! [[ "${current}" =~ ${semver_re} ]]; then
    echo "错误: VERSION.txt 里的版本号不合法: ${current}" >&2
    echo "      期望 MAJOR.MINOR[.ALTER][-PRERELEASE][+BUILD]，例如 0.7.0" >&2
    exit 1
fi

# 解析当前版本：base 去掉 +BUILD，core 是核心号，pre 是预发布
base="${current%%+*}"
pre=""
if [[ "${base}" == *-* ]]; then
    pre="${base#*-}"
    core="${base%%-*}"
else
    core="${base}"
fi
IFS=. read -r major minor alter <<< "${core}"
alter="${alter:-0}"
# 归一化数字，避免 "1.02.3" 这类带前导零的写法把前导零带进新版本
major=$(( 10#${major} )); minor=$(( 10#${minor} )); alter=$(( 10#${alter} ))

# 把 --pre 的取值补成完整的预发布串：alpha -> alpha.0，rc.3 -> rc.3
pre_with_counter() {
    case "$1" in
        *.*) printf '%s' "$1" ;;
        *)   printf '%s.0' "$1" ;;
    esac
}

# 当前的预发布标识（alpha.0 -> alpha）；没有预发布或标识是纯数字时用 alpha
current_label() {
    if [ -n "${pre}" ] && [[ "${pre}" =~ ^[A-Za-z] ]]; then
        printf '%s' "${pre%%.*}"
    else
        printf '%s' "alpha"
    fi
}

# 预发布计数加一：alpha.0 -> alpha.1，rc -> rc.0，纯数字 3 -> 4
increment_pre() {
    local p="$1"
    if [[ "${p}" =~ ^[0-9]+$ ]]; then
        printf '%s' "$(( 10#${p} + 1 ))"
    elif [[ "${p}" =~ ^(.*)\.([0-9]+)$ ]]; then
        printf '%s.%s' "${BASH_REMATCH[1]}" "$(( 10#${BASH_REMATCH[2]} + 1 ))"
    else
        printf '%s.0' "${p}"
    fi
}

# 取核心号（去掉预发布与构建元数据）
core_of() {
    local v="${1#v}"
    v="${v%%+*}"
    printf '%s' "${v%%-*}"
}

# 比较两个 semver：$1 低于 $2 返回 0，否则返回 1；+BUILD 不参与比较
ver_lt() {
    local a="$1" b="$2" a_pre b_pre x y i
    a="${a#v}"; b="${b#v}"
    a="${a%%+*}"; b="${b%%+*}"
    if [[ "${a}" == *-* ]]; then a_pre="${a#*-}"; a="${a%%-*}"; else a_pre=""; fi
    if [[ "${b}" == *-* ]]; then b_pre="${b#*-}"; b="${b%%-*}"; else b_pre=""; fi

    local -a ac bc
    IFS=. read -r -a ac <<< "${a}"
    IFS=. read -r -a bc <<< "${b}"
    for i in 0 1 2; do
        x=$(( 10#${ac[i]:-0} ))
        y=$(( 10#${bc[i]:-0} ))
        if [ "${x}" -ne "${y}" ]; then
            if [ "${x}" -lt "${y}" ]; then return 0; else return 1; fi
        fi
    done

    # 核心号相同：有预发布的更小
    if [ -z "${a_pre}" ] && [ -z "${b_pre}" ]; then return 1; fi
    if [ -z "${a_pre}" ]; then return 1; fi
    if [ -z "${b_pre}" ]; then return 0; fi

    local -a ap bp
    IFS=. read -r -a ap <<< "${a_pre}"
    IFS=. read -r -a bp <<< "${b_pre}"
    local n="${#ap[@]}" m="${#bp[@]}" limit
    limit=$(( n < m ? n : m ))
    for (( i = 0; i < limit; i++ )); do
        x="${ap[i]}"; y="${bp[i]}"
        if [ "${x}" = "${y}" ]; then continue; fi
        if [[ "${x}" =~ ^[0-9]+$ && "${y}" =~ ^[0-9]+$ ]]; then
            if [ "$(( 10#${x} ))" -lt "$(( 10#${y} ))" ]; then return 0; else return 1; fi
        fi
        # 数字标识小于字母标识，字母之间按 ASCII 比较
        if [[ "${x}" =~ ^[0-9]+$ ]]; then return 0; fi
        if [[ "${y}" =~ ^[0-9]+$ ]]; then return 1; fi
        if [[ "${x}" < "${y}" ]]; then return 0; else return 1; fi
    done
    if [ "${n}" -lt "${m}" ]; then return 0; fi
    return 1
}

new_pre=""
case "${mode}" in
    "")
        # --set 分支，下面单独处理
        ;;
    major)
        major=$(( 10#${major} + 1 )); minor=0; alter=0
        ;;
    minor)
        minor=$(( 10#${minor} + 1 )); alter=0
        ;;
    patch)
        alter=$(( 10#${alter} + 1 ))
        ;;
    premajor|preminor|prepatch)
        case "${mode}" in
            premajor) major=$(( 10#${major} + 1 )); minor=0; alter=0 ;;
            preminor) minor=$(( 10#${minor} + 1 )); alter=0 ;;
            prepatch) alter=$(( 10#${alter} + 1 )) ;;
        esac
        if [ -n "${pre_label}" ]; then
            new_pre="$(pre_with_counter "${pre_label}")"
        else
            new_pre="$(pre_with_counter "$(current_label)")"
        fi
        ;;
    prerelease)
        if [ -z "${pre}" ]; then
            # 当前是正式版：按 prepatch 起一个新的预发布
            alter=$(( 10#${alter} + 1 ))
            new_pre="$(pre_with_counter "${pre_label:-$(current_label)}")"
        elif [ -n "${pre_label}" ] && [ "${pre_label}" = "$(current_label)" ]; then
            # 同一个标识视为继续计数
            new_pre="$(increment_pre "${pre}")"
        elif [ -n "${pre_label}" ]; then
            # 换了标识，从 0 重新开始
            new_pre="$(pre_with_counter "${pre_label}")"
        else
            new_pre="$(increment_pre "${pre}")"
        fi
        ;;
    release)
        ;;
esac

if [ "${derive_mode}" = true ]; then
    # derive-version.sh 的退出码有含义（2 用法 · 3 工作区不干净 · 4 校验失败 · 5 浅克隆），原样透传
    new="$(bash scripts/ci/derive-version.sh)" || {
        rc=$?
        echo "错误: derive-version.sh 生成版本号失败（退出码 ${rc}），未改动任何文件" >&2
        exit "${rc}"
    }
    new="$(printf '%s' "${new}" | tr -d '[:space:]')"
    if [ -z "${new}" ]; then
        echo "错误: derive-version.sh 没有输出版本号" >&2
        exit 1
    fi
    if ! [[ "${new}" =~ ${semver_re} ]]; then
        echo "错误: derive-version.sh 输出的版本号不合法: ${new}" >&2
        exit 1
    fi
    # 只比较核心号：数字型预发布按 semver 排在 alpha 之前，拿它和当前的 alpha
    # 声明比必然"更低"，属预期情况；核心号更低才是真的倒退
    if ver_lt "$(core_of "${new}")" "$(core_of "${current}")"; then
        echo "警告: derive-version.sh 给出的 ${new} 核心号低于当前版本 ${current}，仍按要求写入" >&2
    fi
elif [ -n "${set_version}" ]; then
    if ! [[ "${set_version}" =~ ${semver_re} ]]; then
        echo "错误: 版本号不合法: ${set_version}" >&2
        echo "      期望 MAJOR.MINOR[.ALTER][-PRERELEASE][+BUILD]，例如 0.8.0" >&2
        exit 1
    fi
    new="${set_version}"
else
    new="${major}.${minor}.${alter}"
    if [ -n "${new_pre}" ]; then
        new="${new}-${new_pre}"
    fi

    if ! [[ "${new}" =~ ${semver_re} ]]; then
        echo "错误: 生成的版本号不合法: ${new}" >&2
        echo "      检查 --pre 的取值，标识只能由字母、数字、点、连字符组成" >&2
        exit 1
    fi

    # 新版本必须严格大于当前版本，防止 --pre 用错时版本回退
    if ! ver_lt "${current}" "${new}"; then
        echo "错误: 新版本 ${new} 没有高于当前版本 ${current}" >&2
        echo "      换个递增类型，或用 --set 直接指定" >&2
        exit 1
    fi
fi

if [ "${dry_run}" = true ]; then
    echo "干跑: ${current} -> ${new}（未写入任何文件）"
    exit 0
fi

# 实际改写与一致性校验都交给 set-version.sh
bash scripts/ci/set-version.sh "${new}"

echo
echo "版本号: ${current} -> ${new}"
if [ "${derive_mode}" = true ]; then
    echo "版本来源: scripts/ci/derive-version.sh"
fi
echo "下一步: 检查 git diff，提交后推送到 master 即可触发 prerelease 构建；"
echo "        若 ${new} 是正式版，create-release.yml 会打 tag 并创建 release。"

#!/usr/bin/env bash
#
# 根据 git 历史与 tag，为当前提交生成带先行版本（prerelease）的 semver 版本号。
#
#   scripts/ci/derive-version.sh                 # 例：0.6.0-29.g619eefa
#   scripts/ci/derive-version.sh --require-clean # 工作区有跟踪文件改动就失败
#   scripts/ci/derive-version.sh --verify        # 校验合法 semver 且不早于最近 tag
#   scripts/ci/derive-version.sh --base 0.7.0    # 覆盖 xmake.lua 里的声明版本
#
# 版本号 = <基准核心号>-<距最近语义化 tag 的提交数>.g<短 SHA>
#
# 基准核心号取自 xmake.lua 的 set_version("X.Y.Z[-PRE]")，也就是发布流程使用的
# 那一份声明。只有当声明版本不高于可达的语义化 tag 时才改用 tag 推算，避免漏改
# 版本号时产物版本退回到已发布版本之前：
#   tag v0.5.0      + 声明 0.6.0-alpha.0  -> 0.6.0
#   tag v0.6.0      + 声明 0.6.0-alpha.0  -> 0.7.0（声明已落后，从 tag 补一个 minor）
#   tag v0.6.0-rc.1 + 声明 0.6.0-rc.1     -> 0.6.0-rc.1（嵌套，保证大于该 tag）
#
# HEAD 正好落在最大 tag 上时，输出去掉 v 前缀的 tag 版本（发布构建）。
# 工作区状态不参与版本号，需要严格时用 --require-clean 显式拦截。
# 浅克隆只要能包含目标 tag、且 tag..HEAD 历史完整就能照常使用；缺 tag 或截断点
# 落在这段区间里才失败（提示加深 fetch-depth），--allow-shallow 可强制继续。
#
# 排序（semver 规范第 11 条）：
#   0.5.0 < 0.6.0-29.g619eefa < 0.6.0-30.gabc1234 < 0.6.0
#   - 提交数按数值比较，不补零（前导零的标识符非法）；
#   - 预发布中数字标识符小于字母标识符，所以纯数字预发布排在 alpha/beta/rc 之前，
#     基准本身带预发布时因此要嵌套成 0.6.0-rc.1.29.g619eefa 才能严格大于该 tag；
#   - 声明里的预发布不参与生成（只用来判断基准号是否已发布）：声明 1.2.1-1 时
#     生成 1.2.1-<n>.g<sha>，按数值排在 1.2.1-1 之后，即把数字预发布当构建计数用；
#   - 短 SHA 保证不同提交（包括分支上提交数相同的情况）版本唯一。
#
# 退出码：0 成功 · 2 用法或解析错误 · 3 --require-clean 下工作区不干净
#         · 4 --verify 校验失败 · 5 浅克隆缺 tag 或历史被截断（可加 --allow-shallow）

set -euo pipefail

# semver 要求按 ASCII 排序比较标识符，固定 C locale，避免不同机器 locale 影响结果
export LC_ALL=C

root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/../.." && pwd -P)"
cd "${root}"

usage() {
    cat <<'EOF'
用法: scripts/ci/derive-version.sh [选项]

  --base <版本号>   覆盖 xmake.lua 里的声明版本
  --require-clean   工作区有未提交的跟踪文件改动时失败（忽略子模块与未跟踪文件）
  --verify          校验输出是合法 semver，且在 HEAD 不在 tag 上时严格大于最近 tag
  --allow-shallow   浅克隆缺 tag 或历史被截断时仍然继续（版本可能不单调）
  -h, --help        显示本帮助

输出为不带 v 前缀的 semver 版本号，例如 0.6.0-29.g619eefa。
EOF
}

# semver 解析、校验与优先级比较；官方正则见 https://semver.org/lang/zh-CN/
SEMVER_AWK='
function semver_ok(v) {
    return v ~ /^v?(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)(-((0|[1-9][0-9]*|[0-9]*[A-Za-z-][0-9A-Za-z-]*)(\.(0|[1-9][0-9]*|[0-9]*[A-Za-z-][0-9A-Za-z-]*))*))?(\+([0-9A-Za-z-]+(\.[0-9A-Za-z-]+)*))?$/
}

# 拆出核心号、预发布、构建元数据；out 是关联数组，数字下标 1..3 为核心号
function split_parts(v, out,   i, core, pre) {
    sub(/^v/, "", v)
    out["build"] = ""
    i = index(v, "+")
    if (i > 0) { out["build"] = substr(v, i + 1); v = substr(v, 1, i - 1) }
    pre = ""
    i = index(v, "-")
    if (i > 0) { pre = substr(v, i + 1); v = substr(v, 1, i - 1) }
    split(v, core, ".")
    out[1] = core[1] + 0
    out[2] = core[2] + 0
    out[3] = core[3] + 0
    out["core"] = v
    out["pre"] = pre
    out["release"] = (pre == "")
}

function is_num(s) { return s ~ /^[0-9]+$/ }

# 字母标识符按 ASCII 比较；数字小于字母；数字按数值比较
function ident_cmp(a, b,   an, bn) {
    if (a == b) return 0
    an = is_num(a); bn = is_num(b)
    if (an && bn) {
        a = a + 0; b = b + 0
        return (a < b) ? -1 : ((a > b) ? 1 : 0)
    }
    if (an) return -1
    if (bn) return 1
    return (a < b) ? -1 : 1
}

function pre_cmp(pa, pb,   a, b, na, nb, i, r) {
    na = (pa == "" ? 0 : split(pa, a, "."))
    nb = (pb == "" ? 0 : split(pb, b, "."))
    for (i = 1; i <= na && i <= nb; i++) {
        r = ident_cmp(a[i], b[i])
        if (r != 0) return r
    }
    if (na == nb) return 0
    return (na < nb) ? -1 : 1
}

function ver_cmp(va, vb,   A, B, i) {
    split_parts(va, A)
    split_parts(vb, B)
    for (i = 1; i <= 3; i++) {
        if (A[i] != B[i]) return (A[i] < B[i]) ? -1 : 1
    }
    if (A["release"] != B["release"]) return A["release"] ? 1 : -1
    return pre_cmp(A["pre"], B["pre"])
}

# 声明版本与最大 tag 取较大者，并换成输出用的基准号；构建元数据一律丢弃
function base_version(d, t,   A, B) {
    split_parts(d, B)
    if (t == "") return B["core"]
    split_parts(t, A)
    # 同核心的预发布 tag 一律以它为基础嵌套(0.6.0-rc.1 -> 0.6.0-rc.1.<n>.g<sha>)
    if (!A["release"] && A["core"] == B["core"]) return A["core"] "-" A["pre"]
    if (ver_cmp(d, t) > 0) return B["core"]
    if (!A["release"]) return A["core"] "-" A["pre"]
    # 声明已落后: 按 minor 递增, patch 归零
    return sprintf("%d.%d.0", A[1], A[2] + 1)
}

BEGIN {
    if (mode == "cmp") { print ver_cmp(a, b); exit 0 }
    if (mode == "base") { print base_version(declared, tag); exit 0 }
}

mode == "max" {
    if (!semver_ok($0)) next
    if (best == "" || ver_cmp($0, best) > 0) best = $0
    next
}

mode == "validate" {
    if (semver_ok($0)) next
    printf "非法 semver 版本号: %s\n", $0 > "/dev/stderr"
    bad = 1
    next
}

END {
    if (mode == "max") print best
    if (mode == "validate") exit bad
}
'

require_clean=false
verify=false
allow_shallow=false
base_override=""

while [ $# -gt 0 ]; do
    case "$1" in
        --base)
            if [ $# -lt 2 ]; then
                echo "错误: --base 需要一个版本号" >&2
                exit 2
            fi
            base_override="$2"
            shift 2
            ;;
        --base=*)        base_override="${1#*=}"; shift ;;
        --require-clean) require_clean=true; shift ;;
        --verify)        verify=true; shift ;;
        --allow-shallow) allow_shallow=true; shift ;;
        -h|--help)       usage; exit 0 ;;
        *)               echo "错误: 未知参数 $1" >&2; usage >&2; exit 2 ;;
    esac
done

if ! git rev-parse --git-dir >/dev/null 2>&1; then
    echo "错误: 当前目录不在 git 仓库里" >&2
    exit 2
fi
if ! git rev-parse --verify --quiet HEAD >/dev/null; then
    echo "错误: 仓库还没有提交，无法生成版本号" >&2
    exit 2
fi

if [ "${require_clean}" = true ]; then
    # 子模块改动通常与本次构建无关（本仓库的 docs/thirdparty 常驻改动），不参与判断；
    # 未跟踪文件多是构建产物，也不参与判断
    dirty="$(git status --porcelain --untracked-files=no --ignore-submodules=all)"
    if [ -n "${dirty}" ]; then
        echo "错误: 工作区有未提交的跟踪文件改动，--require-clean 要求干净" >&2
        printf '%s\n' "${dirty}" >&2
        exit 3
    fi
fi

declared="${base_override}"
if [ -z "${declared}" ]; then
    declared="$(sed -n 's/^[[:space:]]*set_version[[:space:]]*([[:space:]]*"\([0-9][0-9A-Za-z.+-]*\)".*/\1/p' xmake.lua | head -n 1)"
fi
if [ -z "${declared}" ]; then
    echo "错误: 从 xmake.lua 解析不到 set_version(\"X.Y.Z\")，可用 --base 指定" >&2
    exit 2
fi
if ! printf '%s\n' "${declared}" | awk -v mode=validate "${SEMVER_AWK}"; then
    echo "提示: 可用 --base 指定合法版本号" >&2
    exit 2
fi

# 只认可达的语义化 tag，不合规 tag 直接忽略；
# 不用 git describe 是因为它按“最近”选 tag，本仓库会选中移动 tag prerelease
max_tag="$(git tag --merged HEAD --list '*' | awk -v mode=max "${SEMVER_AWK}")"

head_commit="$(git rev-parse HEAD)"
tag_commit=""
if [ -n "${max_tag}" ]; then
    tag_commit="$(git rev-parse --verify --quiet "${max_tag}^{commit}" || true)"
fi

# 浅克隆：tag 抓到了、且 tag..HEAD 这段历史完整，提交数就是准的，可以照常生成；
# 没抓到 tag，或者浅克隆的截断点落在 tag..HEAD 里（典型是合并进来的侧分支被截断，
# 缺的提交既不在 tag 的祖先里、也不在已抓取的范围里），提交数会算少，版本不再单调。
# 前提是版本 tag 随历史递增——更早的 tag 不会带着更高的版本号。
if [ "$(git rev-parse --is-shallow-repository)" = true ]; then
    shallow_file="$(git rev-parse --git-path shallow)"
    shallow_problem=""
    if [ -z "${tag_commit}" ]; then
        shallow_problem="浅克隆里没有抓到可用的语义化 tag"
    elif [ -f "${shallow_file}" ] && git rev-list "${tag_commit}..HEAD" \
        | grep -xF -f "${shallow_file}" >/dev/null; then
        shallow_problem="浅克隆在 tag ${max_tag} 与 HEAD 之间被截断"
    fi
    if [ -n "${shallow_problem}" ]; then
        if [ "${allow_shallow}" = false ]; then
            echo "错误: ${shallow_problem}，提交数会少算，版本号不再单调" >&2
            echo "      请让 fetch-depth 覆盖到目标 tag 及其到 HEAD 的完整历史（或设 0），并确认 fetch-tags: true" >&2
            echo "      确定要用已抓取的部分计算，可加 --allow-shallow" >&2
            exit 5
        fi
        echo "警告: ${shallow_problem}，按已抓取的历史计算提交数，版本号可能不单调" >&2
    fi
fi

if [ -n "${tag_commit}" ] && [ "${head_commit}" = "${tag_commit}" ]; then
    # HEAD 就在 tag 上：这是发布构建，原样输出 tag 的版本号（去掉 v 前缀）
    version="${max_tag#v}"
else
    base="$(awk -v mode=base -v declared="${declared}" -v tag="${max_tag}" "${SEMVER_AWK}" </dev/null)"
    short_sha="$(git rev-parse --short=7 HEAD)"
    if [ -n "${tag_commit}" ]; then
        distance="$(git rev-list --count "${tag_commit}..HEAD")"
    else
        distance="$(git rev-list --count HEAD)"
    fi

    if [[ "${base}" == *-* ]]; then
        version="${base}.${distance}.g${short_sha}"
    else
        version="${base}-${distance}.g${short_sha}"
    fi
fi

if [ "${verify}" = true ]; then
    if ! printf '%s\n' "${version}" | awk -v mode=validate "${SEMVER_AWK}"; then
        echo "错误: 生成的版本号不合法: ${version}" >&2
        exit 4
    fi
    if [ -n "${tag_commit}" ] && [ "${head_commit}" != "${tag_commit}" ]; then
        cmp_result="$(awk -v mode=cmp -v a="${version}" -v b="${max_tag}" "${SEMVER_AWK}" </dev/null)"
        if [ "${cmp_result}" -le 0 ]; then
            echo "错误: 生成的版本 ${version} 没有大于最近 tag ${max_tag}" >&2
            exit 4
        fi
    fi
fi

printf '%s\n' "${version}"

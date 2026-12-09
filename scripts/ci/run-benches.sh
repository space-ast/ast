#!/usr/bin/env bash
#
# 依次运行 benches/ 下的 Google Benchmark 程序，把每个程序的结果写成 JSON。
#
#   scripts/ci/run-benches.sh [输出目录]      # 默认 bench-out
#
# 每个 bm*.cpp 都是独立的可执行文件（各自带 BENCHMARK_MAIN），所以这里逐个跑。
# 输出路径必须用绝对路径：xmake run 会把工作目录切到目标文件所在目录（build/ 下），
# 相对路径会落到那里去。
#
# 参数含义：
#   --benchmark_min_time=0.3s   每次重复至少跑 0.3 秒，样本太少的用例结果不稳。
#                               benchmark 1.9 起必须带单位后缀，写 0.3 会一直告警
#   --benchmark_repetitions=3   同一用例重复 3 次，后面只取中位数
#   --benchmark_report_aggregates_only=true
#                               只输出 _median/_mean/_stddev/_cv，避免同一用例在
#                               JSON 里出现多条同名记录
#   --benchmark_time_unit=ns    固定单位，便于跨次比较
#
# 不启用 --benchmark_enable_random_interleaving：它要求 benchmark >= 1.8，而且重复
# 是连续跑的，打乱顺序对同一个用例的稳定性没有帮助。

set -euo pipefail

root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/../.." && pwd -P)"
cd "$root"

out="${1:-bench-out}"
mkdir -p "$out"
out="$(cd "$out" && pwd)"

for src in benches/bm*.cpp; do
    name="$(basename "$src" .cpp)"
    echo "==> $name"
    # benchmark 的参数要放在目标名之后，xmake 会原样转发给被测程序；
    # 不能写成 `xmake run "$name" -- ...`，那样 -- 会被当成第一个参数传给 benchmark。
    xmake run "$name" \
        --benchmark_out="$out/$name.json" \
        --benchmark_out_format=json \
        --benchmark_time_unit=ns \
        --benchmark_min_time=0.3s \
        --benchmark_repetitions=3 \
        --benchmark_report_aggregates_only=true
done

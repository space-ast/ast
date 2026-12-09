#!/usr/bin/env python3
"""把多个 Google Benchmark 的 JSON 结果合并成一份。

每个 bm*.cpp 都是独立的可执行文件，各自输出一份 JSON；github-action-benchmark
的 googlecpp 解析器只吃单个 {"benchmarks": [...]}，所以这里把它们拼起来，并用
程序名给用例名加前缀，避免不同程序里的同名用例互相覆盖。

带 --benchmark_repetitions 时，Google Benchmark 会为同一用例输出
<name>_median / _mean / _stddev / _cv 四条记录，这里只保留 _median。

用法：merge-bench-json.py <结果目录>
结果写到 <结果目录>/merged.json，原始的每程序 JSON 保留不动。
"""

import glob
import json
import os
import sys

MEDIAN_SUFFIX = "_median"


def load_benchmarks(path):
    # utf-8-sig：容忍 Windows 上用编辑器另存时带上的 BOM
    with open(path, encoding="utf-8-sig") as f:
        return json.load(f).get("benchmarks", [])


def main():
    if len(sys.argv) != 2:
        print(f"usage: {sys.argv[0]} <bench-out-dir>", file=sys.stderr)
        return 2

    out_dir = sys.argv[1]
    merged = []
    for path in sorted(glob.glob(os.path.join(out_dir, "*.json"))):
        program = os.path.splitext(os.path.basename(path))[0]
        if program == "merged":
            continue

        benches = load_benchmarks(path)
        # 有聚合结果时只保留中位数；没开 repetitions 时保持原样
        medians = [b for b in benches if b.get("name", "").endswith(MEDIAN_SUFFIX)]
        if medians:
            benches = medians

        for bench in benches:
            name = bench.get("name", "")
            if name.endswith(MEDIAN_SUFFIX):
                name = name[: -len(MEDIAN_SUFFIX)]
            bench["name"] = f"{program}/{name}"
            merged.append(bench)

    if not merged:
        print(f"no benchmark results found in {out_dir}", file=sys.stderr)
        return 1

    out_path = os.path.join(out_dir, "merged.json")
    with open(out_path, "w", encoding="utf-8") as f:
        json.dump({"benchmarks": merged}, f, ensure_ascii=False, indent=2)
    print(f"merged {len(merged)} benchmarks -> {out_path}")
    return 0


if __name__ == "__main__":
    sys.exit(main())

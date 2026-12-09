# 性能基准图表页

`index.html` 是 github-action-benchmark 的默认图表页，只改了一处：Chart.js 从
`cdn.jsdelivr.net` 换成 `cdn.staticfile.net`（jsdelivr 在国内多数网络下打不开）。

这个页面和数据一起放在**独立的数据仓库**里，由 `.github/workflows/perf.yml` 使用：

- 数据仓库：默认 `space-ast/ast-bench-data`，对应 `perf.yml` 里的 `BENCH_DATA_REPO`
- 分支：`main`（`BENCH_DATA_BRANCH`）
- 数据目录：`dev/bench/`，里面是 action 生成的 `data.js` 和这里的 `index.html`

单独开仓库是为了不和 `gh-pages` 打架：`deploy-docs.yml` 部署文档时会把整个
`gh-pages` 覆盖掉，benchmark 历史放那里活不过一次文档发布。

## 现状与维护

数据仓库 `space-ast/ast-bench-data` 已经建好（public，`main` 分支），`dev/bench/index.html`
也已提交，Pages 已开启：<https://space-ast.github.io/ast-bench-data/dev/bench/>。

需要维护的三件事：

1. **token**：`perf.yml` 用 secret `BENCH_DATA_TOKEN`，它必须能读写 `ast-bench-data`，
   并且能在本仓库发 PR 评论。`RELEASE_TOKEN` **不行**：它是 fine-grained 且只授权了
   `ast`，push 数据仓库会报 `Permission to space-ast/ast-bench-data.git denied`
   （clone 能成功只是因为数据仓库是 public）。

   fine-grained token 的仓库权限对选中的仓库统一生效，两种做法：

   - 新建 token，选中 `space-ast/ast` + `space-ast/ast-bench-data`，
     权限勾 Contents: Read and write、Pull requests: Read and write；或
   - 给 `RELEASE_TOKEN` 加上 `ast-bench-data` 仓库（Settings → Developer settings
     → Fine-grained tokens），再把同一个值存成 `BENCH_DATA_TOKEN`。

   设置 secret：

   ```bash
   gh secret set BENCH_DATA_TOKEN -R space-ast/ast
   ```

   如果只想让 token 能写数据仓库、不需要 PR 评论，可以只选 `ast-bench-data` 并给
   Contents 读写，同时把 `perf.yml` 里的 `comment-on-alert` 关掉（否则评论会 403）。

2. **页面**：`index.html` 只在不存在时才会被 action 生成的默认页替代，所以这份不会被覆盖；
   改了 `benches/dashboard/index.html` 之后要手动同步到数据仓库：

   ```bash
   git clone git@github.com:space-ast/ast-bench-data.git
   cp benches/dashboard/index.html ast-bench-data/dev/bench/
   cd ast-bench-data && git add -A && git commit -m "chore: sync dashboard" && git push
   ```

   如果哪天把它删了，默认页会回来，CDN 又指回 jsdelivr。

3. **图表页**（已开启）：数据仓库 Settings → Pages → Deploy from a branch → `main` / `(root)`，
   地址是 `https://space-ast.github.io/ast-bench-data/dev/bench/`。

第一条基线由 master 上的一次运行建立：合入本分支后 push master，或在 Actions 页面
选 master 手动触发「性能基准」。在第一条基线出现之前，PR 上的性能任务能跑通，
但不会产生对比结论。

## 判定规则

- 每个用例比较的是中位数（`--benchmark_repetitions=3` 取 `_median`）。
- `110%`：比基线慢 10% 以上 → 在 PR 里评论告警。
- `130%`：慢 30% 以上 → 任务失败。
- 托管 runner 的噪声有 5%~10%，这两个值先放宽，攒一段时间历史再收紧。
- 只在 `push: master` 和 master 上的手动触发会更新基线；PR 只比较、不写数据。

## 本地跑一遍

```bash
# 只在本地产出 merged.json；页面本身要靠数据仓库里的 data.js，本地看不了
xmake f --build_benches=y -m release
xmake -y -g benches
xmake cpdata
bash scripts/ci/run-benches.sh bench-out
python3 scripts/ci/merge-bench-json.py bench-out
```

## 换 CDN

如果 staticfile 也不通，可替换成（都验证过 200）：

- `https://cdn.bootcdn.net/ajax/libs/Chart.js/2.9.2/Chart.min.js`
- `https://registry.npmmirror.com/chart.js/2.9.2/files/dist/Chart.min.js`
- `https://fastly.jsdelivr.net/npm/chart.js@2.9.2/dist/Chart.min.js`

改完记得同步到数据仓库（重新执行第 3 步）。

-- 性能测试工程（Benchmark）
-- 由根 xmake.lua 的 --build_benches=y 选项引入；benchmark 包不可用时该选项构建会直接报错
set_group("benches")

add_deps(
    "AstCore",
    "AstUtil",
    "AstOpt",
    "AstMock",
    "AstMath",
    "AstScript",
    "AstWeather",
    "AstSPICE",
    "AstSim",
    "AstLoader",
    "AstHarness",
    "AstAgent",
    "AstCmd",
    "AstTest",
    "AstFault",
    "AstEngine",
    "AstVisualization",
    "AstPlot"
)

-- 与 tests/ 保持一致的依赖环境，保证 ast/* 头文件和可选依赖的宏都可用
add_packages("benchmark")
add_packages("fmt")
add_packages("matplotplusplus")
add_packages("agg")
add_packages("cspice")
add_packages("gtest")
add_packages("libcurl", {links = {}})
add_packages("cpp-httplib", "duktape", "openvbs", {links = {}})

-- 按工程实际解析到的包自动添加 AST_WITH_* 宏
add_rules("ast.project_package_defines")

if is_plat("windows") then
    add_cxflags("/utf-8")
end

set_warnings("more")

-- 每个 bm*.cpp 是一个独立的二进制目标，同时注册到 benchmark 测试组
if has_package("benchmark") then
    -- 注意 pattern：xmake 的 "**/" 至少要匹配一层子目录，**/*.cpp 匹配不到
    -- benches 目录下的文件本身，这里必须用 **.cpp
    local bm_files = os.files("**.cpp")
    for _, file in ipairs(bm_files) do
        local basename = path.basename(file)
        target(basename)
            add_files(file)
            set_kind("binary")
            add_tests("benchmark")
    end
end

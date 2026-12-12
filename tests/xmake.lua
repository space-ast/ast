set_group("tests")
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

add_packages("fmt")
add_packages("matplotplusplus")
add_packages("agg")
add_packages("cspice")
-- 添加gtest库依赖（可选）
add_packages("gtest")
-- 确保测试代码在运行时能找到libcurl库
add_packages("libcurl", {links = {}})
-- 插件相关测试需要对应的 AST_WITH_* 宏；插件运行时动态加载，这里只引入包、不链接
add_packages("cpp-httplib", "duktape", "openvbs", {links = {}})

-- 按工程实际解析到的包自动添加 AST_WITH_* 宏
add_rules("ast.project_package_defines")

-- 确保 msvc 使用静态库中的 main() 函数
if is_plat("windows") then
    add_ldflags("/INCLUDE:main", {force = true})
end

if is_plat("windows") and has_config("with_com") then
    add_defines("AST_WITH_COM")
    add_deps("AstCOM")
end

if is_plat("windows") then
    add_cxflags("/utf-8")
end


set_warnings("more")

-- 单元测试代码（如果没有gtest库，则使用内置测试框架 AstTest/TestFramework.hpp）
local test_files1 = os.files("**/test*.cpp|gui/**")
for _, file in ipairs(test_files1) do
    local basename = path.basename(file)
    target(basename)
        add_files(file)
        set_kind("binary")
        add_tests("unittest")
end
local test_files2 = os.files("**/test*.cxx")
for _, file in ipairs(test_files2) do
    local basename = path.basename(file)
    target(basename)
        add_files(file)
        set_kind("binary")
end

-- 模糊测试
if has_package("fuzztest") then
    local fuzz_files = os.files("**/fuzz*.cpp")
    for _, file in ipairs(fuzz_files) do
        local basename = path.basename(file)
        target(basename)
            set_kind("binary")
            add_files(file)
            set_languages("c++17")
            add_packages("fuzztest")
            add_tests("fuzztest")
        target_end()
    end
end


-- GUI测试代码
if has_package("qt") then
    local test_files = os.files("gui/**.cpp")
    for _, file in ipairs(test_files) do
        -- local targetname = file:gsub("[\\/]", "_"):gsub("%.[^.]*$", "")
        local basename = path.basename(file)
        target(basename)
            add_rules("qt.widgetapp")
            set_values("windows.subsystem", "console")
            add_files(file)
            add_deps("AstUiCore", "AstChart")
            add_frameworks("QtWidgets", "QtGui", "QtCore")
            add_packages("qwt")
        target_end()
    end
end


-- 脚本测试代码
local asc_files = os.files("**/*.asc")
for _, file in ipairs(asc_files) do
    local targetname = file:gsub("[\\/]", "_"):gsub("%.[^.]*$", "")
    local basename = path.basename(file)
    local filepath = path.join(os.scriptdir(), file)
    target(basename)
        -- add_files(file)
        set_kind("phony")
        add_deps("ascript")
        add_tests("script")
        local run = function(target, opt)
            import("core.project.project")
            import("private.action.run.runenvs")

            local target = project.target("ascript")
            if target then
                local outfile
                local errfile
                -- opt 为 nil 说明是 run，否则是 test，需要捕获输出和错误
                if opt then
                    outfile = os.tmpfile()
                    errfile = os.tmpfile()
                end
                local targetfile = path.absolute(target:targetfile())
                local runargs = {filepath}
                local addenvs, setenvs = runenvs.make(target)
                local ok, syserrors = os.execv(targetfile, runargs, {
                    try = opt ~= nil, curdir = target:rundir(),
                    envs = runenvs.join(addenvs, setenvs),
                    stdout = outfile, stderr = errfile
                })
                if opt then
                    local outdata = os.isfile(outfile) and io.readfile(outfile) or ""
                    local errdata = os.isfile(errfile) and io.readfile(errfile) or ""
                    os.tryrm(outfile)
                    os.tryrm(errfile)
                    if #outdata > 0 then
                        opt.stdout = outdata
                    end
                    if #errdata > 0 then
                        opt.stderr = errdata
                    end
                end
                return ok == 0
            end
        end
        on_test(run)
        on_run(run)
end

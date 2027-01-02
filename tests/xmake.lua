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
add_packages("cspice")
-- 添加gtest库依赖（可选）
add_packages("gtest")
-- 确保测试代码在运行时能找到libcurl库
add_packages("libcurl", {links = {}})
-- 插件相关测试需要对应的 AST_WITH_* 宏；插件运行时动态加载，这里只引入包、不链接
add_packages("cpp-httplib", "duktape", "openvbs", "cminpack", {links = {}})

-- 与各插件目标的启用条件保持一致，供插件测试区分“未构建”和“创建失败”
if has_config("build_plugins") and not is_plat("wasm") then
    add_defines("AST_TEST_SNOPT_PLUGIN_ENABLED")
    if has_package("cminpack") then
        add_defines("AST_TEST_MINPACK_PLUGIN_ENABLED")
    end
    if has_package("ipopt") then
        add_defines("AST_TEST_IPOPT_PLUGIN_ENABLED")
    end
    if has_package("nlopt") then
        add_defines("AST_TEST_NLOPT_PLUGIN_ENABLED")
    end
end

-- 按工程实际解析到的包自动添加 AST_WITH_* 宏
add_rules("ast.project_package_defines")

-- 确保 msvc 使用静态库中的 main() 函数
if is_plat("windows") then
    if is_arch("x86") then
        add_ldflags("/INCLUDE:_main", {force = true})
    else -- x64 and arm64
        add_ldflags("/INCLUDE:main", {force = true})
    end
end

if is_plat("windows") and has_config("with_com") then
    add_defines("AST_WITH_COM")
    add_deps("AstCOM")
end


set_warnings("more")

-- 单元测试代码（如果没有gtest库，则使用内置测试框架 AstTest/TestFramework.hpp）
local test_files1 = os.files("**/test*.cpp")
for _, file in ipairs(test_files1) do
    local basename = path.basename(file)
    target(basename)
        add_files(file)
        set_kind("binary")
        add_tests("unittest")
        if basename == "testIpoptSolver" and has_package("ipopt") then
            add_packages("ipopt")
            -- Ipopt 的 Windows 运行时 DLL 位于包 bin 目录，补充到测试运行 PATH
            on_load(function(target)
                local pkg = target:pkg("ipopt")
                if pkg then
                    target:add("runenvs", "PATH", path.join(pkg:installdir({readonly = true}), "bin"))
                end
            end)
        elseif basename == "testNLoptSolver" and has_package("nlopt") then
            add_packages("nlopt")
        end
    target_end()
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
-- 给每个 GUI 测试目标注册一个 gui 测试：
--   * 用 Qt 的 offscreen 平台运行，不依赖显示器，在 CI 上也能运行
--   * 设置 AST_GUI_TEST_AUTO_QUIT 环境变量，让程序在界面初始化的布局/绘制事件处理完之后自动退出
--     由实际事件处理进度决定，不是固定延时，见 gui/uitest_support.cpp
if has_package("qt") then
    local gui_support_file = "gui/uitest_support.cpp"   -- 界面测试相关支撑逻辑的代码文件

    -- GUI 测试运行器：离屏运行目标程序，捕获输出，非零退出码判定失败
    local function run_gui_test(target, opt)
        import("private.action.run.runenvs")

        local outfile = os.tmpfile()
        local errfile = os.tmpfile()
        -- 用空文件作为 stdin，部分程序会等待回车，重定向到空文件后读到 EOF 能立即返回
        local infile = os.tmpfile()
        io.writefile(infile, "")
        local addenvs, setenvs = runenvs.make(target)
        setenvs["QT_QPA_PLATFORM"] = {"offscreen"}
        setenvs["AST_GUI_TEST_AUTO_QUIT"] = {"1"}
        local runargs = table.wrap(opt.runargs or target:get("runargs"))
        local ok, syserrors = os.execv(path.absolute(target:targetfile()), runargs, {
            try = true,
            curdir = target:rundir(),
            envs = runenvs.join(addenvs, setenvs),
            stdin = infile, stdout = outfile, stderr = errfile
        })
        local outdata = os.isfile(outfile) and io.readfile(outfile) or ""
        local errdata = os.isfile(errfile) and io.readfile(errfile) or ""
        os.tryrm(infile)
        os.tryrm(outfile)
        os.tryrm(errfile)
        if #outdata > 0 then
            opt.stdout = outdata
        end
        if #errdata > 0 then
            opt.stderr = errdata
        end
        if ok ~= 0 then
            opt.errors = string.format("run %s failed, exit code: %s%s", opt.name, tostring(ok),
                syserrors and (", " .. syserrors) or "")
        end
        return ok == 0
    end

    local test_files = os.files("**/gui*.cpp")
    for _, file in ipairs(test_files) do
        local basename = path.basename(file)
        target(basename)
            add_rules("ast.qt.widgetapp")
            set_values("windows.subsystem", "console")
            add_files(file)
            add_files(gui_support_file)
            add_deps("AstUiCore", "AstChart")
            add_frameworks("QtWidgets", "QtGui", "QtCore")
            add_packages("qwt")
            add_tests("gui")
            on_test(run_gui_test)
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
        add_deps("script")
        add_tests("script")
        local run = function(target, opt)
            import("core.project.project")
            import("private.action.run.runenvs")

            local target = project.target("script")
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
            else
                print("target 'script' not found, skip")
            end
        end
        on_test(run)
        on_run(run)
end

-- 工具插件管理面板插件：编译为独立动态库，运行时由主程序扫描
if not is_plat("wasm") and has_package("qt") then
    target("AstPluginUiToolManager")
        set_kind("shared")
        add_rules("ast.qt.shared")
        add_files("**.cpp")
        add_deps("AstUiUtil")
end

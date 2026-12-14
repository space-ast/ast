-- 动态数据更新插件：把 AstUiDataUpdate 的更新对话框封装成界面工具
if not is_plat("wasm") and has_package("qt") then
    target("AstPluginUiDataUpdate")
        set_kind("shared")
        add_rules("ast.qt.shared")
        add_files("**.cpp")
        add_deps("AstUiUtil", "AstUiDataUpdate")
end

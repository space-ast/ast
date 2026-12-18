target("pilot-launcher")
    add_rules("ast.qt.widgetapp")
    add_files("**.cpp")
    add_deps("AstUiPilot", "AstUiCore")
    set_default(false)
    if not has_package("qt") and not is_plat("wasm") then
        set_enabled(false)
    end

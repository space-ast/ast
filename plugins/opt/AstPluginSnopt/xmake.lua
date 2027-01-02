-- SNOPT 求解器插件：SNOPT 动态库在运行时按需加载，插件本身不直接链接 SNOPT
if not is_plat("wasm") then
    target("AstPluginSnopt")
        set_kind("shared")
        add_files("**.cpp")
        add_headerfiles("**.hpp", {prefixdir="AstPluginSnopt"})
        add_deps("AstOpt", "AstUtil")
        add_defines("AST_BUILD_PLUGIN_SNOPT")
end

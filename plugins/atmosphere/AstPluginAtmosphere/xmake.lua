-- 大气模型插件：编译为独立动态库，运行时由主程序扫描加载（不参与链接）
target("AstPluginAtmosphere")
    set_kind("shared")
    add_files("**.cpp")
    add_headerfiles("**.hpp", {prefixdir="AstPluginAtmosphere"})
    add_headerfiles("**.h", {prefixdir="AstPluginAtmosphere"})
    add_deps("AstCore")
    add_defines("AST_BUILD_PLUGIN_ATMOSPHERE")

-- Ipopt 求解器插件：编译为独立动态库，运行时由主程序扫描加载（不参与链接）
if has_package("ipopt") and not is_plat("wasm") then
    target("AstPluginIpopt")
        set_kind("shared")
        add_files("**.cpp")
        add_headerfiles("**.hpp", {prefixdir="AstPluginIpopt"})
        add_deps("AstOpt", "AstUtil")
        add_packages("ipopt")
        add_defines("AST_BUILD_PLUGIN_IPOPT")
        -- 打包时不过滤没有依赖到的动态库，避免 ipopt 等依赖未被打包
        set_policy("install.strip_packagelibs", false)
end

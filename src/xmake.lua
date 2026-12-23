-- 导入子目录配置
includes("*/xmake.lua")

-- 定义项目编译宏
add_defines("AST_BUILD_LIB")

-- 在 include/ast/ 目录下生成转发头文件
set_values("ast.forwarding_headers", true)

if is_plat("windows") and is_mode("debug") then
    set_suffixname("_d") -- windows的调试库使用_d后缀(D后缀对一些工程名无法程序区分，例如AstCmd、AstOD)
end

-- for gcc: 将一些警告转换为错误，以发现潜在的问题
if is_plat("linux") or is_plat("mingw") then
    add_cxflags("-Werror=uninitialized")
    add_cxflags("-Werror=init-self")
    add_cxflags("-Werror=maybe-uninitialized")
    add_cxflags("-Werror=missing-field-initializers")
    -- C++ 专用警告
    add_cxxflags("-Werror=effc++")
    add_cxxflags("-Werror=reorder")
end



add_deps("AstConfig")

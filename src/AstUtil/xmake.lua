target("AstUtil")
    set_kind("shared")
    add_files("**.cpp")
    add_files("**.cxx")
    add_files("**.ts")
    add_files("Platform/IO.cpp", {unity_group="IO"})
    add_headerfiles("**.hpp", {prefixdir="AstUtil"})
    add_headerfiles("**.h", {prefixdir="AstUtil"})
    add_defines("AST_BUILD_LIB_UTIL")
    add_packages("fmt")
    -- add_extrafiles("xmake.lua")   
    if is_plat("linux") then
        add_syslinks("dl", "pthread")
    end
    if is_plat("windows", "mingw") then
        add_syslinks("advapi32", "ole32", "oleaut32", "uuid", "shell32", "user32", "shlwapi")
    end


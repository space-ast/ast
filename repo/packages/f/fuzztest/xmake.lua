package("fuzztest")
    local fuzztest_dir = path.join(os.scriptdir(), "../../../../thirdparty/fuzztest")
    if os.exists(path.join(fuzztest_dir, "xmake.lua")) then
        set_sourcedir(fuzztest_dir)
    else
        add_urls("https://gitcode.com/space-ast/fuzztest.git")
        add_urls("https://github.com/space-ast/fuzztest.git")
    end
    set_policy("package.librarydeps.strict_compatibility", true)
    add_deps("gtest", "abseil", "re2")
    add_configs("shared", {description = "Build shared library.", default = false, type = "boolean", readonly = true})
    on_install(function (package)
        package:addenv("PATH", "bin")
        local configs = {}
        if package:config("shared") then
            configs.kind = "shared"
        elseif not package:is_plat("windows", "mingw") and package:config("pic") ~= false then
            configs.cxflags = "-fPIC"
        end
        import("package.tools.xmake").install(package, configs)
    end)
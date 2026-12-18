-- 超长数据目录测试的辅助工具
target("prepare-longpath-data")
    add_files("*.cpp")
    set_kind("binary")
    add_deps("AstUtil", "AstCore", "AstTest")

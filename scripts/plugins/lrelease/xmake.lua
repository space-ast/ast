-- 编译 .ts 翻译源文件为 .qm
task("lrelease")
    set_menu{
        usage = "xmake lrelease",
        description = "编译 Qt .ts 翻译源文件为 .qm"
    }
    on_run("main")
task_end()

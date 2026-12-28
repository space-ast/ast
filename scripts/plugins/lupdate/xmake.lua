-- 更新 .ts 翻译源文件
task("lupdate")
    set_menu{
        usage = "xmake lupdate",
        description = "更新 Qt .ts 翻译源文件"
    }
    on_run("main")
task_end()

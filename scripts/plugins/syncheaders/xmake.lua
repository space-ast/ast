-- 自定义任务：根据 target 的头文件声明生成 include 下的转发头文件
task("syncheaders")
    set_menu{
        usage = "xmake syncheaders",
        description = "根据 target 的头文件声明生成 include 下的转发头文件"
    }
    on_run("main")
task_end()

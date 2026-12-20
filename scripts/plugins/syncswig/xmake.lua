
task("syncswig")
    set_menu{
        usage = "xmake syncswig",
        description = "同步SWIG接口文件"
    }
    on_run(function ()
        os.exec("python " .. path.join(os.projectdir(), "scripts/gen_swig_interface.py"))
    end)
task_end()

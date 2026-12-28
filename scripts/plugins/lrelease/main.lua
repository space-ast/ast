-- 将每个 target 的 Qt .ts 翻译源文件编译为 .qm
-- 与构建期的 ast.ts 规则使用相同的输出路径和 qt.ts.lrelease.flags 参数

import("core.project.project")
import("core.base.task")
import("lib.detect.find_file")

local function _find_qt_tool(qt, toolname)
    local search_dirs = {}
    if qt then
        if qt.bindir_host then table.insert(search_dirs, qt.bindir_host) end
        if qt.bindir then table.insert(search_dirs, qt.bindir) end
        if qt.libexecdir_host then table.insert(search_dirs, qt.libexecdir_host) end
        if qt.libexecdir then table.insert(search_dirs, qt.libexecdir) end
    end
    local filename = is_host("windows") and (toolname .. ".exe") or toolname
    local tool = find_file(filename, search_dirs)
    if tool then
        return tool
    end
    local toolinfo = import("lib.detect.find_tool")(toolname)
    return toolinfo and toolinfo.program
end

local function _get_qt(target)
    local qt = target:data("qt")
    if not qt then
        -- 不依赖 Qt 的内核模块也可能带有 .ts，需要单独查找 Qt 工具
        local find_qt = import("detect.sdks.find_qt")
        qt = find_qt(nil, {verbose = false})
    end
    return qt
end

local function _get_flags(target, name)
    local flags = table.wrap(target:get(name) or {})
    table.join2(flags, table.wrap(target:values(name) or {}))
    return flags
end

local function _get_ts_files(target)
    local ts_files = {}
    for _, sourcebatch in pairs(target:sourcebatches()) do
        if (sourcebatch.rulename == "ast.ts" or sourcebatch.rulename == "qt.ts")
            and sourcebatch.sourcefiles then
            for _, tsfile in ipairs(sourcebatch.sourcefiles) do
                table.insert(ts_files, tsfile)
            end
        end
    end
    return ts_files
end

-- 编译一个 target 的 .ts 文件
function _release_target(target)
    if not target:is_enabled() then
        return
    end

    local ts_files = _get_ts_files(target)
    if #ts_files == 0 then
        return
    end

    local qt = _get_qt(target)
    local lrelease = _find_qt_tool(qt, "lrelease")
    assert(lrelease and os.isexec(lrelease), "lrelease not found for target " .. target:name())

    for _, tsfile in ipairs(ts_files) do
        local outputdir = target:targetdir()
        local fileconfig = target:fileconfig(tsfile)
        if fileconfig and fileconfig.prefixdir then
            if path.is_absolute(fileconfig.prefixdir) then
                outputdir = fileconfig.prefixdir
            else
                outputdir = path.join(target:targetdir(), fileconfig.prefixdir)
            end
        end
        local outfile = path.join(outputdir, path.basename(tsfile) .. ".qm")
        os.mkdir(outputdir)

        local lrelease_argv = {path(tsfile), "-qm", path(outfile)}
        table.join2(lrelease_argv, _get_flags(target, "qt.ts.lrelease.flags"))
        print("compiling.qt.ts %s", tsfile)
        os.vrunv(lrelease, lrelease_argv)
    end
end

function main()
    task.run("config", {}, {disable_dump = true})

    local oldir = os.cd(project.directory())
    for _, target in pairs(project.targets()) do
        _release_target(target)
    end
    os.cd(oldir)
end

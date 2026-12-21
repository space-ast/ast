-- 更新每个 target 的 Qt .ts 翻译源文件
-- 改写自 xmake 官方 rules/qt/ts/xmake.lua 的 on_config
-- 1. 构建期不执行，只在 `xmake lupdate` 时更新 .ts 文件
-- 2. 展开 AST_NAMESPACE_BEGIN/END 宏，并将 _()/N_() 改写为等价的 Qt 写法
-- 3. 支持 target 值 qt.ts.lupdate.flags 追加 lupdate 参数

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

local function _get_flags(target, name)
    local flags = table.wrap(target:get(name) or {})
    table.join2(flags, table.wrap(target:values(name) or {}))
    return flags
end

local function _get_qt(target)
    local qt = target:data("qt")
    if not qt then
        --不依赖 Qt 的内核模块也可能带有 .ts，需要单独查找 Qt 工具
        local find_qt = import("detect.sdks.find_qt")
        qt = find_qt(nil, {verbose = false})
    end
    return qt
end

local function _prepare_source_file(target, sourcefile)
    local content = io.readfile(sourcefile)
    if not content then
        return sourcefile
    end
    local prepared = content
    -- lupdate 不会展开宏，故这里在源码副本中展开宏，让 lupdate 能识别命名空间
    prepared = prepared:gsub("AST_NAMESPACE_BEGIN", "namespace ast {")
    prepared = prepared:gsub("AST_NAMESPACE_END", "}")
    -- 在源码副本中将 _()/N_() 改写为等价的 Qt 调用，让 lupdate 能识别
    prepared = prepared:gsub('%f[%w_]_%s*%(%s*"', 'QCoreApplication::translate("", "')
    prepared = prepared:gsub('%f[%w_]N_%s*%(%s*"', 'QT_TRANSLATE_NOOP("", "')
    if prepared == content then
        return sourcefile
    end
    local projectdir = os.projectdir()
    local relpath = path.relative(path.absolute(sourcefile), projectdir)
    local dstfile = path.join(target:autogendir(), "rules", "qt", "ts", "sources", relpath)
    os.mkdir(path.directory(dstfile))
    io.writefile(dstfile, prepared)
    return path.relative(path.absolute(dstfile), projectdir)
end

-- 更新一个 target 的 .ts 文件
function _update_target(target)
    if not target:is_enabled() then
        return
    end

    -- get source file
    local autogenroot = path.absolute(target:autogendir({root = true})):lower()
    local sourcefile_ts
    local source_files = {}
    for _, sourcebatch in pairs(target:sourcebatches()) do
        if sourcebatch.rulename == "qt.ts" or sourcebatch.rulename == "ast.ts" then
            sourcefile_ts = sourcebatch.sourcefiles
        else
            if sourcebatch.sourcefiles then
                for _, sourcefile in ipairs(sourcebatch.sourcefiles) do
                    -- 配置阶段 unity build 规则会把生成的 unity_*.cpp 加入 sourcebatch，
                    -- 这些文件会 include 未经命名空间宏展开的原始 .cpp，跳过它们
                    local absfile = path.absolute(sourcefile):lower()
                    if not absfile:startswith(autogenroot) then
                        table.insert(source_files, sourcefile)
                    end
                end
            end
        end
    end
    if not sourcefile_ts or #sourcefile_ts == 0 or #source_files == 0 then
        return
    end

    -- get lupdate
    local qt = assert(_get_qt(target), "qt not found in target " .. target:name())
    
    local lupdate = _find_qt_tool(qt, "lupdate")
    assert(os.isexec(lupdate), "lupdate not found!")

    local lupdate_argv = {
        "-no-obsolete",
        "-tr-function-alias",
        "QT_TRANSLATE_NOOP+=NC_,QT_TRANSLATE_NOOP+=AST_TRANSLATE_NOOP,QT_TR_NOOP+=AST_TR_NOOP"
    }
    table.join2(lupdate_argv, _get_flags(target, "qt.ts.lupdate.flags"))

    -- 生成展开命名空间宏的源码副本并保存源文件列表
    for index, sourcefile in ipairs(source_files) do
        source_files[index] = _prepare_source_file(target, sourcefile)
    end
    source_files = table.unique(source_files)

    -- 使用 @list 文件而不是 -project JSON
    -- Qt 5.7 等旧版 lupdate 不支持 -project，且 @list 允许与 -I 等参数一起使用
    local list_path = path.join(target:autogendir(), "rules", "qt", "ts", "sources.txt")
    os.mkdir(path.directory(list_path))
    io.writefile(list_path, table.concat(source_files, "\n") .. "\n")
    table.join2(lupdate_argv, {"@" .. tostring(path(list_path))})

    for _, tsfile in ipairs(sourcefile_ts) do
        local tsargv = {}
        table.join2(tsargv, lupdate_argv)
        table.join2(tsargv, {"-ts", path(tsfile)})
        print("updating.qt.ts %s", tsfile)
        os.vrunv(lupdate, tsargv)
    end
end

function main()
    -- 先执行配置流程
    task.run("config", {}, {disable_dump = true})

    local oldir = os.cd(project.directory())
    for _, target in pairs(project.targets()) do
        _update_target(target)
    end
    os.cd(oldir)
end

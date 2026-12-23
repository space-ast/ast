-- 根据 library target 的 headerfiles 声明生成 include/ 转发头文件，并在 include/ast/ 下生成按文件名归并的转发头文件
import("core.project.config")
import("core.project.project")

-- 仅在内容变化时写文件；返回本次是否发生更新（0/1），方便统计
function _writefile_if_changed(file, content)
    if os.isfile(file) and io.readfile(file) == content then
        return 0
    end
    os.mkdir(path.directory(file))
    io.writefile(file, content)
    return 1
end

-- 为单个 target 生成 include/<Module>/<文件名> 转发头，
-- 并清理该 target 目录下已不在 headerfiles 声明中的多余文件；
-- 返回 (总数, 更新数, 删除数)
function _sync_target_forwarding_headers(target, includedir)
    local allheaders = {}
    local count, updated, removed = 0, 0, 0
    local srcfiles, dstfiles = target:headerfiles(includedir, {installonly = true})
    if srcfiles then
        for i, srcfile in ipairs(srcfiles) do
            local src = path.absolute(srcfile)
            local dst = path.absolute(dstfiles[i])
            -- 转发头位于 include/<Module>/，其中用相对路径指向真实源文件
            local relpath = path.relative(src, path.directory(dst)):gsub("\\", "/")
            count = count + 1
            allheaders[dst] = true
            updated = updated + _writefile_if_changed(dst, format('#include "%s"\n', relpath))
        end
    end
    -- target 目录归 target 管理：不在本次声明集合里的文件都视为过期
    for _, file in ipairs(os.files(path.join(includedir, target:name(), "**"))) do
        if not allheaders[path.absolute(file)] then
            os.rm(file)
            removed = removed + 1
        end
    end
    return count, updated, removed
end

-- 在 src/<Module>/<Module>.hpp 生成聚合头，包含该模块除自身外的所有公开头文件
function _sync_target_aggregate_header(target, includedir)
    local targetdir = target:scriptdir()
    local targetname = target:name()
    local aggregateheader = targetname .. ".hpp"
    local srcfiles, dstfiles = target:headerfiles(includedir, {installonly = true})
    if not dstfiles or #dstfiles == 0 then
        return 0, 0
    end
    local headers = {}
    for i = 1, #dstfiles do
        local filename = path.filename(dstfiles[i])
        -- 聚合头不能 include 自己
        if filename ~= aggregateheader then
            local rel = path.relative(path.absolute(dstfiles[i]), includedir):gsub("\\", "/")
            table.insert(headers, rel)
        end
    end
    table.sort(headers)
    local lines = {format("// %s 工程聚合头文件\n", targetname)}
    for _, rel in ipairs(headers) do
        table.insert(lines, format('#include "%s"\n', rel))
    end
    return 1, _writefile_if_changed(path.join(targetdir, aggregateheader), table.concat(lines))
end

-- 遍历所有 library target：生成模块聚合头和转发头，随后清理
-- include/ 下其他目录中指向不存在文件的单行转发头
function _sync_targets_forwarding_headers(includedir)
    local count, updated, removed = 0, 0, 0
    local aggregate_count, aggregate_updated = 0, 0
    local targetnames = {}
    for _, target in ipairs(project.ordertargets()) do
        if target:is_library() then
            -- 记录已由单个 target 处理的目录名，避免后面重复扫描
            targetnames[target:name()] = true
            -- 生成聚合头，确保后续头文件枚举能发现它并生成对应的转发头
            local aggregate, aggregate_change = _sync_target_aggregate_header(target, includedir)
            aggregate_count = aggregate_count + aggregate
            aggregate_updated = aggregate_updated + aggregate_change
            local target_count, target_updated, target_removed = _sync_target_forwarding_headers(target, includedir)
            count = count + target_count
            updated = updated + target_updated
            removed = removed + target_removed
        end
    end
    -- 当前未加载 target 遗留的目录只做保守清理：仅删除转发目标已不存在的头文件
    for _, dir in ipairs(os.dirs(path.join(includedir, "*"))) do
        local dirname = path.filename(dir)
        if dirname ~= "ast" and not targetnames[dirname] then
            for _, file in ipairs(os.files(path.join(dir, "**"))) do
                local content = io.readfile(file):gsub("\r\n", "\n")
                -- 仅匹配单行 #include 转发头，多行聚合头等不受影响
                local relpath = content:match('^#include%s+"([^"\r\n]+)"%s*$')
                if relpath then
                    -- 转发路径相对于当前转发头所在目录
                    local forwarded = path.normalize(path.join(path.directory(file), path.translate(relpath)))
                    if not os.isfile(forwarded) then
                        os.rm(file)
                        removed = removed + 1
                    end
                end
            end
        end
    end
    print("%d forwarding headers, %d updated, %d removed", count, updated, removed)
    print("%d aggregate headers, %d updated", aggregate_count, aggregate_updated)
end

-- 为显式设置了 ast.forwarding_headers=true 的 target 生成 include/ast/ 转发头；
-- 同名头文件会合并到同一个文件里，每个来源一行 #include
function _sync_ast_forwarding_headers(includedir)
    local asts = {}
    for _, target in ipairs(project.ordertargets()) do
        if target:is_library() and target:values("ast.forwarding_headers") == true then
            local srcfiles, dstfiles = target:headerfiles(includedir, {installonly = true})
            if srcfiles then
                for i = 1, #srcfiles do
                    local rel = path.relative(path.absolute(dstfiles[i]), includedir):gsub("\\", "/")
                    local filename = path.filename(rel)
                    asts[filename] = asts[filename] or {}
                    table.insert(asts[filename], rel)
                end
            end
        end
    end

    local count, updated = 0, 0
    for filename, sources in pairs(asts) do
        table.sort(sources)
        -- if #sources > 1 then
        --     print("%-30s %s", filename, table.concat(sources, ", "))
        -- end
        local lines = {}
        -- 同名头文件可能来自多个模块，按路径排序后逐行写入
        for _, src in ipairs(sources) do
            table.insert(lines, format('#include "%s"\n', src))
        end
        count = count + 1
        updated = updated + _writefile_if_changed(path.join(includedir, "ast", filename), table.concat(lines))
    end
    -- include/ast/ 是纯生成目录，删除本次不再需要的文件
    local removed = 0
    for _, file in ipairs(os.files(path.join(includedir, "ast", "*"))) do
        if not asts[path.filename(file)] then
            os.rm(file)
            removed = removed + 1
        end
    end
    print("%d ast headers, %d updated, %d removed", count, updated, removed)
end

function main()
    config.load()
    local includedir = path.join(project.directory(), "include")
    -- 生成聚合头并更新模块转发头，再基于它们生成 ast 聚合转发头
    _sync_targets_forwarding_headers(includedir)
    _sync_ast_forwarding_headers(includedir)
end

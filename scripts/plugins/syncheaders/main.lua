-- 根据 library target 的 headerfiles 声明生成 include/ 转发头文件，并在 include/ast/ 下生成按文件名归并的转发头文件
import("core.project.config")
import("core.project.project")

function _writefile_if_changed(file, content)
    if os.isfile(file) and io.readfile(file) == content then
        return 0
    end
    os.mkdir(path.directory(file))
    io.writefile(file, content)
    return 1
end

function _sync_target_forwarding_headers(target, includedir)
    local allheaders = {}
    local count, updated, removed = 0, 0, 0
    local srcfiles, dstfiles = target:headerfiles(includedir, {installonly = true})
    if srcfiles then
        for i, srcfile in ipairs(srcfiles) do
            local src = path.absolute(srcfile)
            local dst = path.absolute(dstfiles[i])
            local relpath = path.relative(src, path.directory(dst)):gsub("\\", "/")
            count = count + 1
            allheaders[dst] = true
            updated = updated + _writefile_if_changed(dst, format('#include "%s"\n', relpath))
        end
    end
    for _, file in ipairs(os.files(path.join(includedir, target:name(), "**"))) do
        if not allheaders[path.absolute(file)] then
            os.rm(file)
            removed = removed + 1
        end
    end
    return count, updated, removed
end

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

function _sync_targets_forwarding_headers(includedir)
    local count, updated, removed = 0, 0, 0
    local aggregate_count, aggregate_updated = 0, 0
    for _, target in ipairs(project.ordertargets()) do
        if target:is_library() then
            local target_count, target_updated, target_removed = _sync_target_forwarding_headers(target, includedir)
            count = count + target_count
            updated = updated + target_updated
            removed = removed + target_removed
            local aggregate, aggregate_change = _sync_target_aggregate_header(target, includedir)
            aggregate_count = aggregate_count + aggregate
            aggregate_updated = aggregate_updated + aggregate_change
        end
    end
    print("%d forwarding headers, %d updated, %d removed", count, updated, removed)
    print("%d aggregate headers, %d updated", aggregate_count, aggregate_updated)
end

function _sync_ast_forwarding_headers(includedir)
    local asts = {}
    for _, target in ipairs(project.ordertargets()) do
        if target:is_library() and target:values("ast.forwarding_headers") == true then
            local srcfiles, dstfiles = target:headerfiles(includedir, {installonly = true})
            if srcfiles then
                for i = 1, #srcfiles do
                    local rel = path.relative(path.absolute(dstfiles[i]), includedir):gsub("\\", "/")
                    if rel ~= path.filename(rel) then
                        local filename = path.filename(rel)
                        asts[filename] = asts[filename] or {}
                        table.insert(asts[filename], rel)
                    end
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
        for _, src in ipairs(sources) do
            table.insert(lines, format('#include "%s"\n', src))
        end
        count = count + 1
        updated = updated + _writefile_if_changed(path.join(includedir, "ast", filename), table.concat(lines))
    end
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
    _sync_targets_forwarding_headers(includedir)
    _sync_ast_forwarding_headers(includedir)
end

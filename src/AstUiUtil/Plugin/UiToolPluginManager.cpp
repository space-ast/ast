///
/// @file      UiToolPluginManager.cpp
/// @brief     界面工具插件管理器实现
/// @author    axel
/// @date      2026-11-22
/// @copyright 版权所有 (C) 2026-present, SpaceAST项目.
///
/// SpaceAST项目（https://github.com/space-ast/ast）
/// 本软件基于 Apache 2.0 开源许可证分发。
/// 您可在遵守许可证条款的前提下使用、修改和分发本软件。
/// 许可证全文请见：
///
///    http://www.apache.org/licenses/LICENSE-2.0
///
/// 重要须知：
/// 软件按"现有状态"提供，无任何明示或暗示的担保条件。
/// 除非法律要求或书面同意，作者与贡献者不承担任何责任。
/// 使用本软件所产生的风险，需由您自行承担。

#include "UiToolPluginManager.hpp"
#include "UiLanguage.hpp"
#include "UiToolProvider.hpp"
#include "AstUtil/FileLock.hpp"
#include "AstUtil/FileSystem.hpp"
#include "AstUtil/IO.hpp"
#include "AstUtil/LibraryLoader.hpp"
#include "AstUtil/Logger.hpp"
#include "AstUtil/PluginLoader.hpp"
#include "AstUtil/PluginRegistry.hpp"
#include "AstUtil/ScopeExit.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <map>
#include <utility>

AST_NAMESPACE_BEGIN

namespace
{

/// @brief 工具 id 是否合法
/// @details 只允许字母、数字与 _ . -，避免出现不便查找或写进配置后难以转义的键
bool isValidToolId(const std::string& id)
{
    if (id.empty() || id.size() > 64)
        return false;

    for (char c : id)
    {
        const unsigned char u = static_cast<unsigned char>(c);
        if (!std::isalnum(u) && c != '_' && c != '.' && c != '-')
            return false;
    }
    return true;
}

/// @brief 从 JSON 对象中取字段，不存在返回 nullptr
const JsonValue* findMember(const std::map<std::string, JsonValue>& object, const char* key)
{
    auto it = object.find(key);
    return it == object.end() ? nullptr : &it->second;
}

/// @brief 节点是否至少包含一个非空字符串
/// @details 纯字符串直接判断自身；多语言对象只要任意一个语言值是非空字符串即可，
///          避免当前语言恰好为空串时把还有其它语种的条目丢掉
bool hasNonEmptyText(const JsonValue& node)
{
    if (node.isString())
        return !node.toString().empty();

    if (!node.isObject())
        return false;

    for (const auto& kv : node.getObject())
    {
        if (kv.second.isString() && !kv.second.toString().empty())
            return true;
    }
    return false;
}

/// @brief 把元数据里的图标字段解析成绝对路径
/// @details 相对路径按插件动态库所在目录解析；文件不存在时返回空串
std::string resolveIconPath(const std::string& pluginPath, const std::string& icon)
{
    if (icon.empty())
        return std::string();

    const fs::path iconPath(icon);
    if (iconPath.is_absolute())
        return fs::exists(iconPath) ? iconPath.string() : std::string();

    const fs::path full = fs::path(pluginPath).parent_path() / iconPath;
    return fs::exists(full) ? full.string() : std::string();
}

/// @brief 默认配置文件路径：<libdir>/config/uitoolplugin.json
std::string defaultConfigPath()
{
    return (fs::path(aLibDir()) / "config" / "uitoolplugin.json").string();
}

} // namespace


void UiToolPluginManager::ParseTools(const std::string& pluginPath,
                                     const PluginMetadata& metadata,
                                     std::vector<UiToolPluginEntry>& out)
{
    if (!metadata.json_.isObject())
    {
        aWarning(_("插件 '%s' 的元数据不是 JSON 对象，未声明任何界面工具"), pluginPath.c_str());
        return;
    }

    const std::map<std::string, JsonValue>& root = metadata.json_.getObject();

    const JsonValue* toolsNode = findMember(root, "tools");
    if (!toolsNode || !toolsNode->isObject())
    {
        aWarning(_("插件 '%s' 的元数据缺少 tools 对象，未声明任何界面工具"), pluginPath.c_str());
        return;
    }

    int api = 1;
    if (const JsonValue* apiNode = findMember(root, "api"))
        api = apiNode->toInt(1);

    const bool apiCompatible = (api == kUiToolApiVersion);
    if (!apiCompatible)
    {
        aWarning(_("插件 '%s' 的接口版本 %d 与主程序支持的 %d 不一致，相关工具不可用"), pluginPath.c_str(), api, kUiToolApiVersion);
    }

    for (const auto& kv : toolsNode->getObject())
    {
        const std::string& id = kv.first;

        if (!isValidToolId(id))
        {
            aWarning(_("插件 '%s' 的工具 id '%s' 非法（只允许字母、数字与 _ . -，长度不超过 64）"),
                     pluginPath.c_str(), id.c_str());
            continue;
        }

        if (!kv.second.isObject())
        {
            aWarning(_("插件 '%s' 的工具 '%s' 描述不是对象，已跳过"),
                     pluginPath.c_str(), id.c_str());
            continue;
        }

        const std::map<std::string, JsonValue>& object = kv.second.getObject();

        // title 保持原始节点：纯字符串要求非空，多语言对象要求至少一种语言有非空文本
        const JsonValue* titleNode = findMember(object, "title");
        if (!titleNode || !hasNonEmptyText(*titleNode))
        {
            aWarning(_("插件 '%s' 的工具 '%s' 缺少可用的 title，已跳过"),
                     pluginPath.c_str(), id.c_str());
            continue;
        }

        JsonValue tooltip;
        if (const JsonValue* node = findMember(object, "tooltip"))
            tooltip = *node;

        int order = 100;
        if (const JsonValue* node = findMember(object, "order"))
            order = node->toInt(100);

        bool required = false;
        if (const JsonValue* node = findMember(object, "required"))
            required = node->toBool(false);

        std::string iconPath;
        if (const JsonValue* node = findMember(object, "icon"))
            iconPath = resolveIconPath(pluginPath, node->toString());

        // 构造函数是私有的，只能在这里构造后移动进容器
        // （emplace_back 由 allocator 直接构造，访问不到私有构造）
        UiToolPluginEntry entry(id, *titleNode, std::move(tooltip),
                                std::move(iconPath), order, api, required);
        if (!apiCompatible)
        {
            entry.state_ = EUiToolState::eIncompatible;
            entry.error_ = std::string("插件接口版本不匹配：主程序支持 ") + std::to_string(kUiToolApiVersion) +"，插件声明 " + std::to_string(api);
        }
        out.push_back(std::move(entry));
    }
}


UiToolPluginEntry::UiToolPluginEntry(std::string id,
                                     JsonValue title,
                                     JsonValue tooltip,
                                     std::string iconPath,
                                     int order,
                                     int api,
                                     bool required)
    : id_(std::move(id))
    , title_(std::move(title))
    , tooltip_(std::move(tooltip))
    , iconPath_(std::move(iconPath))
    , order_(order)
    , api_(api)
    , required_(required)
{
}


std::string UiToolPluginEntry::title(StringView lang) const
{
    return aUiResolveText(title_, lang);
}


std::string UiToolPluginEntry::title() const
{
    return title(aUiCurrentLanguage());
}


std::string UiToolPluginEntry::tooltip(StringView lang) const
{
    return aUiResolveText(tooltip_, lang);
}


std::string UiToolPluginEntry::tooltip() const
{
    return tooltip(aUiCurrentLanguage());
}


std::string UiToolPluginEntry::pluginPath() const
{
    return plugin_ ? plugin_->filepath() : std::string();
}


UiToolPluginManager& UiToolPluginManager::Instance()
{
    static UiToolPluginManager instance;
    return instance;
}


errc_t UiToolPluginManager::scanPlugins()
{
    aEnsurePluginsScanned();

    // 只重建清单：已加载的库不会卸载，刷新前仍存在的工具保留其运行期状态
    std::vector<UiToolPluginEntry> previous = std::move(tools_);
    tools_.clear();

    std::vector<PluginLoader*> plugins = aPluginRegistry().plugins<IUiToolProvider>();
    for (PluginLoader* loader : plugins)
    {
        if (!loader)
            continue;

        std::vector<UiToolPluginEntry> parsed;
        ParseTools(loader->filepath(), loader->metadata(), parsed);

        for (UiToolPluginEntry& info : parsed)
        {
            if (const UiToolPluginEntry* duplicate = findTool(info.id()))
            {
                aWarning(_("界面工具 id 重复：'%s'（'%s' 与 '%s'），后注册者被忽略"),
                         info.id().c_str(),
                         duplicate->pluginPath().c_str(),
                         loader->filepath().c_str());
                continue;
            }

            info.plugin_ = loader;

            for (const UiToolPluginEntry& old : previous)
            {
                if (old.id() == info.id())
                {
                    // 必需工具始终保持启用；即使同 id 的旧条目是可选的且已被禁用
                    info.enabled_ = info.required_ ? true : old.enabled_;
                    break;
                }
            }

            tools_.push_back(std::move(info));
        }
    }

    std::stable_sort(tools_.begin(), tools_.end(),
                     [](const UiToolPluginEntry& lhs, const UiToolPluginEntry& rhs) {
                         if (lhs.order() != rhs.order())
                             return lhs.order() < rhs.order();
                         return lhs.id() < rhs.id();
                     });

    emit toolsChanged();
    return eNoError;
}


errc_t UiToolPluginManager::refresh()
{
    errc_t rc = scanPlugins();
    if (rc != eNoError)
        return rc;
    return load();
}


UiToolPluginEntry* UiToolPluginManager::findTool(StringView id)
{
    const std::string key(id);
    for (UiToolPluginEntry& info : tools_)
    {
        if (info.id() == key)
            return &info;
    }
    return nullptr;
}


const UiToolPluginEntry* UiToolPluginManager::findTool(StringView id) const
{
    const std::string key(id);
    for (const UiToolPluginEntry& info : tools_)
    {
        if (info.id() == key)
            return &info;
    }
    return nullptr;
}


const UiToolPluginEntry* UiToolPluginManager::tool(StringView id) const
{
    return findTool(id);
}


errc_t UiToolPluginManager::setToolEnabled(StringView id, bool enabled)
{
    UiToolPluginEntry* info = findTool(id);
    if (!info)
        return eErrorNotFound;

    if (info->required_ && !enabled)
        return eErrorReadonly;

    if (info->enabled_ != enabled)
    {
        info->enabled_ = enabled;
        emit toolEnabledChanged(QString::fromStdString(info->id()), enabled);
    }
    return eNoError;
}


errc_t UiToolPluginManager::save(JsonValue& json) const
{
    json.clear();
    json.setObject();
    for (const UiToolPluginEntry& info : tools_)
    {
        JsonValue item;
        item["enabled"] = JsonValue(info.enabled());
        json[info.id()] = std::move(item);
    }
    return eNoError;
}


errc_t UiToolPluginManager::load(const JsonValue& json)
{
    if (!json.isObject())
    {
        aWarning(_("工具插件启用状态不是 JSON 对象，已忽略"));
        return eErrorInvalidType;
    }
    bool changed = false;
    // 只更新 JSON 中列出的工具，其余工具保持原状态
    for (UiToolPluginEntry& info : tools_)
    {
        if (info.required_)
            continue;
        const JsonValue& state = json[info.id()];
        if (state.isNull())
            continue;
        // 必需工具始终保持启用，配置里的禁用项无效
        const bool enabled = state["enabled"].toBool();
        if (info.enabled_ != enabled)
        {
            info.enabled_ = enabled;
            changed = true;
        }
    }
    if(changed)
        emit toolsChanged();
    return eNoError;
}


errc_t UiToolPluginManager::save(StringView path) const
{
    if (path.empty())
        return eErrorInvalidParam;

    const std::string filepath(path);

    // 父目录不存在时自动创建，方便宿主直接写到配置目录
    std::error_code ec;
    const fs::path file(filepath);
    const fs::path parent = file.parent_path();
    if (!parent.empty())
        fs::create_directories(parent, ec);

    // 用跨进程文件锁串行化保存，避免多个进程同时写入文件
    FileLock lock(filepath + ".lock");
    if (lock.lock() != eNoError)
    {
        aWarning(_("无法锁定工具插件启用状态文件：'%s'"), filepath.c_str());
        return eErrorInvalidFile;
    }

    // 先写同目录下的临时文件，完整写入后再替换目标，避免并发读取到半写的 JSON
    const fs::path temp(filepath + ".tmp");
    FILE* fp = ast_fopen(temp.string().c_str(), "wb");
    if (!fp)
    {
        aWarning(_("无法写入工具插件启用状态文件：'%s'"), filepath.c_str());
        return eErrorInvalidFile;
    }

    JsonValue json;
    save(json);
    const std::string text = json.toJsonString(2);
    const size_t written = std::fwrite(text.data(), 1, text.size(), fp);
    const bool writeOk = (written == text.size());
    const bool closeOk = (std::fclose(fp) == 0);

    if (!writeOk || !closeOk)
    {
        aWarning(_("工具插件启用状态文件写入不完整：'%s'"), filepath.c_str());
        fs::remove(temp);
        return eErrorInvalidFile;
    }

    if (!fs::rename(temp, file))
    {
        aWarning(_("无法替换工具插件启用状态文件：'%s'"), filepath.c_str());
        fs::remove(temp);
        return eErrorInvalidFile;
    }
    return eNoError;
}


errc_t UiToolPluginManager::load(StringView path)
{
    if (path.empty())
        return eErrorInvalidParam;

    const std::string filepath(path);

    std::error_code ec;
    if (!fs::exists(filepath, ec) || ec)
    {
        aWarning(_("工具插件启用状态文件不存在：'%s'"), filepath.c_str());
        return eErrorInvalidFile;
    }

    const JsonValue json = JsonValue::FromFile(filepath);
    return load(json);
}


errc_t UiToolPluginManager::save() const
{
    return save(defaultConfigPath());
}


errc_t UiToolPluginManager::load()
{
    const std::string path = defaultConfigPath();

    std::error_code ec;
    if (!fs::exists(path, ec) || ec)
        return eNoError;  // 没有默认配置时保持默认状态

    return load(path);
}


bool UiToolPluginManager::invoke(StringView key, QWidget* parent)
{
    // 调用期间插件可能弹出模态对话框，Qt 会继续分发事件，
    // 没有这个标志的话用户可以在加载过程中再点一次同一个菜单项
    if (invoking_)
        return false;

    UiToolPluginEntry* info = findTool(key);
    if (!info)
        return false;

    if (!info->enabled())
    {
        info->error_ = "该工具已被禁用";
        return false;
    }

    // 加载失败或接口不兼容的条目不调用
    if (info->state_ == EUiToolState::eLoadFailed || info->state_ == EUiToolState::eIncompatible)
        return false;

    PluginLoader* loader = info->plugin_;
    if (!loader)
    {
        info->state_ = EUiToolState::eLoadFailed;
        info->error_ = "插件加载器为空";
        return false;
    }

    invoking_ = true;
    auto guard = aScopeExit([&]() { invoking_ = false; });
    (void) guard;
    

    // 插件代码可能间接调用 refresh()，使 info 失效，之后一律按 key 重新查找
    auto setFailure = [this, key](EUiToolState state, const std::string& reason) {
        if (UiToolPluginEntry* entry = findTool(key))
        {
            entry->state_ = state;
            entry->error_ = reason;
        }
    };

    try
    {
        const errc_t rc = loader->load();
        if (rc != eNoError)
        {
            const char* reason = aGetLoadError();
            setFailure(EUiToolState::eLoadFailed, std::string("动态库加载失败：") + loader->filepath() + (reason ? std::string("：") + reason : std::string()));
            aWarning(_("界面工具插件加载失败：'%s'"), loader->filepath().c_str());
            return false;
        }

        PluginInstance* instance = loader->instance();
        if (!instance)
        {
            setFailure(EUiToolState::eLoadFailed, std::string("插件入口缺失：") + loader->filepath());
            return false;
        }

        IUiToolProvider* provider = aPluginCast<IUiToolProvider>(instance);
        if (!provider)
        {
            setFailure(EUiToolState::eIncompatible, std::string("插件未实现 IUiToolProvider：") + loader->filepath());
            return false;
        }

        provider->invoke(key, parent);
    }
    catch (...)
    {
        // 插件是任意代码，异常不能穿过 DLL 边界传播
        setFailure(EUiToolState::eInvokeFailed, std::string("插件执行时抛出异常：") + loader->filepath());
        aWarning(_("界面工具插件执行异常：'%s'"), loader->filepath().c_str());
        return false;
    }

    if (UiToolPluginEntry* entry = findTool(key))
    {
        entry->state_ = EUiToolState::eNormal;
        entry->error_.clear();
    }
    return true;
}

AST_NAMESPACE_END

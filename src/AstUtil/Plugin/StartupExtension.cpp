///
/// @file      StartupExtension.cpp
/// @brief     启动扩展插件接口实现
/// @author    axel
/// @date      2026-12-15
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

#include "StartupExtension.hpp"
#include "PluginRegistry.hpp"
#include "AstUtil/Logger.hpp"
#include <vector>

AST_NAMESPACE_BEGIN

errc_t aRunStartupExtensions()
{
    aEnsurePluginsScanned();

    errc_t ret = eNoError;
    std::vector<PluginLoader*> plugins = aPluginRegistry().plugins<IStartupExtension>();
    for (PluginLoader* loader : plugins)
    {
        if (!loader)
            continue;

        try
        {
            PluginInstance* instance = loader->instance();
            if (!instance)
            {
                aWarning(_("启动扩展加载失败：'%s'"), loader->filepath().c_str());
                ret = eError;
                continue;
            }

            IStartupExtension* extension = aPluginCast<IStartupExtension>(instance);
            if (!extension)
            {
                aError(_("启动扩展接口类型不匹配：期望 IStartupExtension：'%s'"), loader->filepath().c_str());
                ret = eError;
                continue;
            }

            extension->onStartup();
        }
        catch (...)
        {
            // 插件是任意代码，异常不能穿过 DLL 边界传播
            aWarning(_("启动扩展执行异常：'%s'"), loader->filepath().c_str());
            ret = eError;
        }
    }

    return ret;
}

AST_NAMESPACE_END

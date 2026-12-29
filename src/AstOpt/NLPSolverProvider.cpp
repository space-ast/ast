///
/// @file      NLPSolverProvider.cpp
/// @brief     非线性规划求解器插件接口宿主 API 实现
/// @details   按插件注册表中的索引键查找求解器提供者并创建求解器实例
/// @author    axel
/// @date      2026-12-29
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

#include "NLPSolverProvider.hpp"
#include "AstUtil/Logger.hpp"
#include "AstUtil/PluginRegistry.hpp"

AST_NAMESPACE_BEGIN

namespace {

/// @brief 按索引键查找 NLP 求解器提供者插件
INLPSolverProvider* findNLPSolverProvider(StringView name)
{
    aEnsurePluginsScanned();

    PluginInstance* instance = aPluginRegistry().find(aInterfaceId<INLPSolverProvider>(), name);
    if (!instance)
        return nullptr;

    INLPSolverProvider* provider = aPluginCast<INLPSolverProvider>(instance);
    if (!provider) {
        aError(_("插件接口类型不匹配：期望 INLPSolverProvider"));
    }
    return provider;
}

} // namespace

INLPSolver* aNLPNewSolver(StringView name)
{
    INLPSolverProvider* provider = findNLPSolverProvider(name);
    if (!provider) {
        aWarning(_("未找到非线性规划求解器插件 '%.*s'，请确认插件已构建并位于可扫描目录"),
                 static_cast<int>(name.size()), name.data());
        return nullptr;
    }

    INLPSolver* solver = provider->create(name);
    if (!solver) {
        aWarning(_("非线性规划求解器插件 '%.*s' 创建求解器失败"),
                 static_cast<int>(name.size()), name.data());
    }
    return solver;
}

std::vector<std::string> aNLPSolverNames()
{
    aEnsurePluginsScanned();
    return aPluginRegistry().keys<INLPSolverProvider>();
}

AST_NAMESPACE_END

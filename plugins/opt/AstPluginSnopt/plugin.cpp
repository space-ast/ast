///
/// @file      plugin.cpp
/// @brief     SNOPT 求解器插件：注册入口
/// @details   本动态库向主程序注册索引键为 "snopt" 的非线性规划求解器提供者
/// @author    axel
/// @date      2026-12-30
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

#include "AstGlobal.h"
#include "AstUtil/PluginInterface.hpp"
#include "AstUtil/Logger.hpp"
#include "AstOpt/NLPSolverProvider.hpp"
#include "AstOpt/SnoptAPI.hpp"
#include "NLPSnoptSolver.hpp"

AST_USING_NAMESPACE

namespace {

/// @brief Snopt 求解器提供者
/// @details 同时继承 PluginInstance 与 INLPSolverProvider，主程序用 aPluginCast 取后者
class SnoptSolverProvider : public PluginInstance, public INLPSolverProvider
{
public:
    NLPSolver* create(StringView key) const override
    {
        if (key == "snopt")
        {
            if(auto api = aSnopt_Find())
                return new NLPSnoptSolver();
            else
                aWarning(_("未找到 SNOPT 动态库，无法创建 SNOPT 求解器"));
        }
        return nullptr;
    }
};

} // namespace

AST_PLUGIN_METADATA(INLPSolverProvider, "snopt")   ///< 插件接口 ID 与注册名
AST_PLUGIN_INSTANCE(SnoptSolverProvider)           ///< 插件实例

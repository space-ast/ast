///
/// @file      plugin.cpp
/// @brief     MINPACK 求解器插件：注册入口
/// @details   本动态库向主程序注册索引键为 "minpack" 的非线性规划求解器提供者
/// @author    axel
/// @date      2027-01-01
/// @copyright 版权所有 (C) 2027-present, SpaceAST项目.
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
#include "AstOpt/NLPSolverProvider.hpp"
#include "NLPMinpackSolver.hpp"

AST_USING_NAMESPACE

namespace {

/// @brief MINPACK 求解器提供者
/// @details 同时继承 PluginInstance 与 INLPSolverProvider，主程序用 aPluginCast 取后者
class MinpackSolverProvider : public PluginInstance, public INLPSolverProvider
{
public:
    NLPSolver* create(StringView key) const override
    {
        if (key == "minpack")
            return new NLPMinpackSolver();
        return nullptr;
    }
};

} // namespace

AST_PLUGIN_METADATA(INLPSolverProvider, "minpack")   ///< 插件接口 ID 与注册名
AST_PLUGIN_INSTANCE(MinpackSolverProvider)           ///< 插件实例

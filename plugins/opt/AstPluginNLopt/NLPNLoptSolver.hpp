///
/// @file      NLPNLoptSolver.hpp
/// @brief     基于 NLopt 的非线性规划求解器插件
/// @details   
/// @author    axel
/// @date      2026-12-31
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

#pragma once

#include "AstGlobal.h"
#include "AstOpt/NLPSolver.hpp"
#include <map>
#include <string>
#include <vector>

#ifdef AST_WITH_NLOPT
#include <nlopt.h>
#endif

AST_NAMESPACE_BEGIN

/// @brief 非线性规划求解器 NLopt
class NLPNLoptSolver final : public NLPSolver
{
public:
    NLPNLoptSolver();
    ~NLPNLoptSolver() override;

    std::string name() const override;
    errc_t solve(NLPProblem& prob, std::vector<double>& xopt) override;
private:
#ifdef AST_WITH_NLOPT

#endif
};

AST_NAMESPACE_END

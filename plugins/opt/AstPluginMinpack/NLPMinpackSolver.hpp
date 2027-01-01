///
/// @file      NLPMinpackSolver.hpp
/// @brief     基于 MINPACK 的非线性方程组求解器插件
/// @details   使用 cminpack 的 Powell 混合法（hybrd1）求解 F(x)=0 形式的方程组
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

#pragma once

#include "AstGlobal.h"
#include "AstOpt/NLPSolver.hpp"
#include <string>

AST_NAMESPACE_BEGIN

/// @brief 基于 MINPACK（cminpack）的非线性方程组求解器
/// @details 仅支持无目标函数、无不等式约束、无边界限制且方程数等于未知数的方程组：
///          F(x) = constraints(x) = 0，直接调用 hybrd1 求根
class NLPMinpackSolver final : public NLPSolver
{
public:
    NLPMinpackSolver();
    ~NLPMinpackSolver() override;

    std::string name() const override;

    errc_t setOptionReal(StringView option, double value) override;
    errc_t getOptionReal(StringView option, double& value) override;

    errc_t solve(NLPProblem& prob, std::vector<double>& xopt) override;

    /// @brief 设置收敛容差，要求为有限正数
    errc_t setTol(double tol);
    double tol() const{return tol_;}

private:
    double tol_{1.0e-8};     ///< hybrd1 收敛容差
};

AST_NAMESPACE_END

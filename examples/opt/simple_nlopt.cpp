///
/// @file      simple_nlopt.cpp
/// @brief     通过 NLopt 求解简单非线性规划问题
/// @details   问题：
///
///                min  -(x2 - 2)^2
///                s.t. -(x1^2 + x2 - 1) = 0
///                     -1 <= x1 <= 1
///
///            最优解为 x* = (1, 0) 或 (-1, 0)，最优目标值 f* = -4。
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

#include "AstUtil/Posix.hpp"

AST_USING_NAMESPACE

#ifdef AST_WITH_NLOPT

#include <nlopt.h>
#include <cmath>
#include <cstdio>

namespace {

/// @brief 目标函数 f(x) = -(x2 - 2)^2
double objective(unsigned /*n*/, const double* x, double* grad, void* /*data*/)
{
    if (grad != nullptr)
    {
        grad[0] = 0.0;
        grad[1] = -2.0 * (x[1] - 2.0);
    }
    return -(x[1] - 2.0) * (x[1] - 2.0);
}

/// @brief 等式约束 h(x) = -(x1^2 + x2 - 1) = 0
double equalityConstraint(unsigned /*n*/, const double* x, double* grad, void* /*data*/)
{
    if (grad != nullptr)
    {
        grad[0] = -2.0 * x[0];
        grad[1] = -1.0;
    }
    return -(x[0] * x[0] + x[1] - 1.0);
}

} // namespace

int main()
{
    // 创建 2 维 SLSQP 求解器
    nlopt_opt opt = nlopt_create(NLOPT_LD_SLSQP, 2);
    if (opt == nullptr)
    {
        std::printf("创建 NLopt 求解器失败\n");
        return 1;
    }

    // 目标函数、变量边界与等式约束
    nlopt_set_min_objective(opt, objective, nullptr);
    nlopt_set_lower_bound(opt, 0, -1.0);
    nlopt_set_upper_bound(opt, 0, 1.0);
    nlopt_add_equality_constraint(opt, equalityConstraint, nullptr, 1e-8);
    nlopt_set_xtol_rel(opt, 1e-8);

    // 初始点与求解
    double x[2] = {0.5, 1.5};
    double f = 0.0;
    const nlopt_result result = nlopt_optimize(opt, x, &f);
    nlopt_destroy(opt);

    if (result < 0)
    {
        posix::printf("NLopt 求解失败，返回状态码: %d\n", static_cast<int>(result));
        return 1;
    }

    posix::printf("最优解 x* = (%.6f, %.6f)，最优目标值 f* = %.6f\n", x[0], x[1], f);
    return 0;
}

#else
int main()
{
    posix::printf("NLopt 库未启用\n");
    return 0;
}
#endif
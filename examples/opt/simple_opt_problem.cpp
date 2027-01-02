///
/// @file      simple_opt_problem.cpp
/// @brief     使用 NLPSolver 求解简单非线性规划问题
/// @details   简单非线性规划问题：
///
///                min  -(x2 - 2)^2
///                s.t. -(x1^2 + x2 - 1) = 0
///                     -1 <= x1 <= 1,  x2 无界
///
///            问题维数 n = 2，等式约束 m = 1，初始点 x = (0.5, 1.5)。
///            最优解为 x* = (1, 0) 或 (-1, 0)，最优目标值 f* = -4。
///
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

#include "AstOpt/NLPProblem.hpp"
#include "AstOpt/NLPSolverProvider.hpp"
#include "AstUtil/Logger.hpp"
#include <memory>
#include <cmath>

AST_USING_NAMESPACE


class SimpleOptProblem: public INLPProblem
{
public:
    SimpleOptProblem() = default;
    ~SimpleOptProblem() override = default;

    errc_t getInfo(NLPInfo& info) const override;
    errc_t evalFitness(NLPConstVector& variables, double* objective, NLPVector& constraints) const override;
    errc_t getBounds(NLPBounds& bounds) const override;
    bool hasBounds() const override { return true;}

    errc_t evalGradient(NLPConstVector& variables, NLPVector& grad) const override;
    bool hasGradient() const override { return true; }

    errc_t getJacobiSparsity(NLPJacInfo& info) const override;
    bool hasJacobiSparsity() const override { return true; }
    errc_t evalJacobi(NLPConstVector& variables, int numConstraint, int nnzJacobi, double* nzElemjacobi) const override;
    bool hasJacobi() const override { return true; }

    errc_t getInitialGuess(NLPVector& variables) const override;
    bool hasInitialGuess() const override { return true; }
};

errc_t SimpleOptProblem::getInfo(NLPInfo& info) const
{
    info.numVariable() = 2;           // 设计变量 x1, x2
    info.numObjective() = 1;          // 单目标
    info.numConstraintEq() = 1;       // 一个等式约束
    info.numConstraintIneq() = 0;     // 无不等式约束
    return eNoError;
}

errc_t SimpleOptProblem::evalFitness(NLPConstVector& variables, double* objective, NLPVector& constraints) const
{
    const double x1 = variables[0];
    const double x2 = variables[1];

    // f(x) = -(x2 - 2)^2
    if (objective != nullptr)
        *objective = -(x2 - 2.0) * (x2 - 2.0);

    // g1(x) = -(x1^2 + x2 - 1)
    if (!constraints.empty())
        constraints[0] = -(x1 * x1 + x2 - 1.0);

    return eNoError;
}

errc_t SimpleOptProblem::getBounds(NLPBounds& bounds) const
{
    // -1 <= x1 <= 1
    bounds.variable().lower()[0] = -1.0;
    bounds.variable().upper()[0] = 1.0;

    // x2 无界，设置为 ±1e19
    bounds.variable().lower()[1] = -1.0e19;
    bounds.variable().upper()[1] = 1.0e19;

    // 等式约束 g1(x) = 0
    bounds.constraint().lower()[0] = 0.0;
    bounds.constraint().upper()[0] = 0.0;
    return eNoError;
}

errc_t SimpleOptProblem::evalGradient(NLPConstVector& variables, NLPVector& grad) const
{
    const double x2 = variables[1];

    // f(x) = -(x2 - 2)^2 相对于 x1 和 x2 的梯度
    // x1 不在目标函数中，梯度为 0
    grad[0] = 0.0;        
    grad[1] = -2.0 * (x2 - 2.0);
    return eNoError;
}

errc_t SimpleOptProblem::getJacobiSparsity(NLPJacInfo& info) const
{
    // Jacobi 矩阵的稀疏结构：
    //   (约束 0, 变量 0)：d g1 / d x1
    //   (约束 0, 变量 1)：d g1 / d x2
    info.idxConstraint_.clear();
    info.idxVariable_.clear();
    info.idxConstraint_.push_back(0);
    info.idxVariable_.push_back(0);
    info.idxConstraint_.push_back(0);
    info.idxVariable_.push_back(1);
    return eNoError;
}

errc_t SimpleOptProblem::evalJacobi(NLPConstVector& variables, int numConstraint, int nnzJacobi, double* nzElemjacobi) const
{
    // 稀疏模式见 getJacobiSparsity：第 0 个元素为 d g1 / d x1，第 1 个元素为 d g1 / d x2
    const double x1 = variables[0];

    nzElemjacobi[0] = -2.0 * x1;
    nzElemjacobi[1] = -1.0;
    return eNoError;
}

errc_t SimpleOptProblem::getInitialGuess(NLPVector& variables) const
{
    // 提供 x 的初值
    variables[0] = 0.5;
    variables[1] = 1.5;
    return eNoError;
}

errc_t solveBySolver(StringView solverName)
{
    NLPProblem prob(new SimpleOptProblem());
    std::unique_ptr<NLPSolver> solver(aNLPNewSolver(solverName));
    if(!solver)
    {
        aWarning(_("创建求解器 %.*s 失败，跳过求解"), solverName.size(), solverName.data());
        return eNoError;
    }
    std::vector<double> xopt;
    errc_t rc = solver->solve(prob, xopt);
    if(rc != eNoError)
    {
        aError(_("求解器 %.*s 求解失败"), solverName.size(), solverName.data());
        return rc;
    }

    constexpr double kFeasibilityTol = 1e-6;
    constexpr double kObjectiveTol = 1e-6;

    if (xopt.size() != 2 || !std::isfinite(xopt[0]) || !std::isfinite(xopt[1]))
    {
        aError(_("求解器 %.*s 返回了无效的最优变量"), solverName.size(), solverName.data());
        return eError;
    }

    NLPInfo info;
    rc = prob.getInfo(info);
    if (rc != eNoError)
        return rc;
    if (info.getNumVariable() != 2 || info.getNumConstraint() != 1)
    {
        aError(_("示例问题的变量数或约束数不正确"));
        return eError;
    }

    NLPBounds bounds;
    std::vector<double> variableLower(static_cast<size_t>(info.getNumVariable()), 0.0);
    std::vector<double> variableUpper(static_cast<size_t>(info.getNumVariable()), 0.0);
    std::vector<double> constraintLower(static_cast<size_t>(info.getNumConstraint()), 0.0);
    std::vector<double> constraintUpper(static_cast<size_t>(info.getNumConstraint()), 0.0);
    bounds.variable().lower() = variableLower;
    bounds.variable().upper() = variableUpper;
    bounds.constraint().lower() = constraintLower;
    bounds.constraint().upper() = constraintUpper;
    rc = prob.getBounds(bounds);
    if (rc != eNoError)
        return rc;

    for (size_t i = 0; i < xopt.size(); ++i)
    {
        if (xopt[i] < bounds.variable().lower()[i] - kFeasibilityTol ||
            xopt[i] > bounds.variable().upper()[i] + kFeasibilityTol)
        {
            aError(_("求解器 %.*s 返回的变量 x[%d] = %.17g 超出边界 [%.17g, %.17g]"),
                   solverName.size(), solverName.data(), static_cast<int>(i), xopt[i],
                   bounds.variable().lower()[i], bounds.variable().upper()[i]);
            return eError;
        }
    }

    std::vector<double> constraint(1, 0.0);
    NLPConstVector variableView(xopt);
    NLPVector constraintView(constraint);
    rc = prob.evalFitness(variableView, nullptr, constraintView);
    if (rc != eNoError)
    {
        aError(_("求解器 %.*s 的结果约束计算失败"), solverName.size(), solverName.data());
        return rc;
    }
    if (!std::isfinite(constraint[0]) || std::fabs(constraint[0]) > kFeasibilityTol)
    {
        aError(_("求解器 %.*s 返回的结果不满足等式约束"), solverName.size(), solverName.data());
        return eError;
    }

    double objective = 0.0;
    rc = prob.evalObjective(2, xopt.data(), &objective);
    if (rc != eNoError)
    {
        aError(_("求解器 %.*s 的结果目标函数计算失败"), solverName.size(), solverName.data());
        return rc;
    }
    if (!std::isfinite(objective))
    {
        aError(_("求解器 %.*s 返回了非有限的目标函数值"), solverName.size(), solverName.data());
        return eError;
    }

    aInfo(_("最优解 x* = (%.6f, %.6f)，最优目标值 f* = %.6f"), xopt[0], xopt[1], objective);
    if (std::fabs(objective + 4.0) > kObjectiveTol)
    {
        aError(_("最优目标值与预期不一致"));
        return eError;
    }
    return eNoError;
}
int main()
{
    std::vector<std::string> solvers = aNLPSolverNames();
    int failed = 0;
    for (const auto& solver : solvers)
    {
        if(solver == "minpack")
            continue;
        aInfo(_("使用求解器: %s"), solver.c_str());
        errc_t rc = solveBySolver(solver);
        if(rc != eNoError)
            failed++;
    }
    return failed;
}

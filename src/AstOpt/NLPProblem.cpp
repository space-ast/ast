///
/// @file      NLPProblem.cpp
/// @brief     非线性规划问题包装类实现
/// @details   将调用转发给 INLPProblem 实现，并负责其生命周期与默认边界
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

#include "NLPProblem.hpp"
#include <algorithm>
#include <cassert>

AST_NAMESPACE_BEGIN

namespace {

/// @brief 未设置上下界时使用的默认无穷界
constexpr double kDefaultInfiniteBound = 1.1e20;

} // namespace

NLPProblem::NLPProblem(INLPProblem* inner)
    : inner_(inner)
{
    assert(inner_ != nullptr);
    if (inner_)
    {
        // 缓存问题维数，供 getBounds 填充默认边界使用
        inner_->getInfo(info_);
    }
}

NLPProblem::~NLPProblem()
{
    delete inner_;
    inner_ = nullptr;
}

errc_t NLPProblem::getInfo(NLPInfo& info) const
{
    if (!inner_)
        return eErrorNullPtr;
    return inner_->getInfo(info);
}

errc_t NLPProblem::evalFitness(const NLPVector& variables, double* objective, NLPVector& constraints) const
{
    if (!inner_)
        return eErrorNullPtr;
    return inner_->evalFitness(variables, objective, constraints);
}

errc_t NLPProblem::evalObjective(int numVariables, const double* variables, double* objective) const
{
    if (!inner_ || !variables || !objective)
        return eErrorNullPtr;
    if (numVariables < 0 || numVariables != info_.getNumVariable())
        return eErrorInvalidParam;

    // 约束视图为空：只计算目标函数值
    NLPVector variableView;
    variableView.data_ = const_cast<double*>(variables);
    variableView.size_ = static_cast<size_t>(numVariables);
    NLPVector noConstraints{};

    return inner_->evalFitness(variableView, objective, noConstraints);
}

errc_t NLPProblem::getBounds(NLPBounds& bounds) const
{
    if (!inner_)
        return eErrorNullPtr;

    // 1. 先填充默认值：变量无界
    if (bounds.variable().size() > 0)
    {
        bounds.variable().lower().setConstant(-kDefaultInfiniteBound);
        bounds.variable().upper().setConstant(kDefaultInfiniteBound);
    }

    // 2. 约束默认值：等式约束为 0；不等式约束为 -∞ <= g <= 0
    if (bounds.constraint().size() > 0)
    {
        const int nec = info_.getNumConstraintEq();   // 等式约束维度
        const int nic = info_.getNumConstraintIneq(); // 不等式约束维度

        std::fill_n(bounds.constraint().lower().data(), nec, 0.0);
        std::fill_n(bounds.constraint().upper().data(), nec, 0.0);
        std::fill_n(bounds.constraint().lower().data() + nec, nic, -kDefaultInfiniteBound);
        std::fill_n(bounds.constraint().upper().data() + nec, nic, 0.0);
    }
    // 3. 再交给问题实现覆盖默认值
    if(inner_->hasBounds())
    {
        return inner_->getBounds(bounds);
    }
    return eNoError;
}

errc_t NLPProblem::evalGradient(const NLPVector& variables, NLPVector& grad) const
{
    if (!inner_)
        return eErrorNullPtr;
    return inner_->evalGradient(variables, grad);
}

bool NLPProblem::hasGradient() const
{
    return inner_ && inner_->hasGradient();
}

errc_t NLPProblem::getJacobiSparsity(NLPJacInfo& info) const
{
    if (!inner_)
        return eErrorNullPtr;
    return inner_->getJacobiSparsity(info);
}

bool NLPProblem::hasJacobiSparsity() const
{
    return inner_ && inner_->hasJacobiSparsity();
}

errc_t NLPProblem::evalJacobi(const NLPVector& variables, int numConstraint, int nnzJacobi, double* nzElemjacobi) const
{
    if (!inner_)
        return eErrorNullPtr;
    return inner_->evalJacobi(variables, numConstraint, nnzJacobi, nzElemjacobi);
}

bool NLPProblem::hasJacobi() const
{
    return inner_ && inner_->hasJacobi();
}

errc_t NLPProblem::getInitialGuess(NLPVector& variables) const
{
    if (!inner_)
        return eErrorNullPtr;
    return inner_->getInitialGuess(variables);
}

bool NLPProblem::hasInitialGuess() const
{
    return inner_ && inner_->hasInitialGuess();
}

AST_NAMESPACE_END

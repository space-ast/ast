///
/// @file      NLPNLoptSolver.cpp
/// @brief
/// @details
/// @author    axel
/// @date      2026-12-31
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

#include "NLPNLoptSolver.hpp"

#ifdef AST_WITH_NLOPT

#include "AstOpt/NLPProblem.hpp"
#include <algorithm>
#include <cmath>
#include <memory>
#include <type_traits>
#include <vector>

#endif

AST_NAMESPACE_BEGIN

#ifdef AST_WITH_NLOPT

namespace {

/// @brief NLPProblem 的上下界中用于表示无界的阈值
constexpr double kNoBound = 1.0e19;

struct NLoptContext;

/// @brief NLopt 侧的一条约束行：result = sign * c[index] + offset
struct NLoptConstraintRow
{
    NLoptConstraintRow(size_t index, int sign, double offset)
        : index_(index), sign_(sign), offset_(offset)
    {
    }

    size_t index_{0};     ///< 原问题中的约束索引（从0开始）
    int sign_{1};         ///< 原约束的符号：+1 或 -1
    double offset_{0.0};  ///< 常量偏移
};

/// @brief NLopt 约束梯度矩阵的一个非零元
struct NLoptJacobiEntry
{
    NLoptJacobiEntry(size_t row, size_t column, size_t index, int sign)
        : row_(row), column_(column), index_(index), sign_(sign)
    {
    }

    size_t row_{0};      ///< 本组 NLopt 约束梯度中的行号
    size_t column_{0};   ///< 变量列号
    size_t index_{0};    ///< 原问题 evalJacobi 输出中的非零元下标
    int sign_{1};        ///< 原约束在该行中的符号：+1 或 -1
};

/// @brief 一组 NLopt 向量约束（等式或不等式）及其回调上下文
struct NLoptConstraintGroup
{
    NLoptContext* context_{};                        ///< 所属的适配上下文
    std::vector<NLoptConstraintRow> rows_{};         ///< NLopt 约束行 -> 原约束的映射
    std::vector<NLoptJacobiEntry> jacobiEntries_{};  ///< 本组 NLopt 约束梯度的非零元
};

/// @brief NLPProblem 到 NLopt 回调的适配上下文
struct NLoptContext
{
    NLPProblem* problem_{};                       ///< 被适配的问题
    nlopt_opt opt_{};                             ///< 所属的 NLopt 优化器
    int numVariable_{0};                          ///< 优化变量个数
    int numConstraint_{0};                        ///< 约束总个数（等式 + 不等式）
    NLoptConstraintGroup equality_{};             ///< 等式约束组
    NLoptConstraintGroup inequality_{};           ///< 不等式约束组
    std::vector<double> constraintValues_{};      ///< 原约束值缓冲，长度 numConstraint
    std::vector<double> jacobiValues_{};          ///< 原问题 evalJacobi 输出的非零元值缓冲

    /// @brief 通知 NLopt 中止优化
    void forceStop()
    {
        if (opt_) nlopt_force_stop(opt_);
    }
};

/// @brief nlopt_opt 的删除器，供 std::unique_ptr 使用
struct NLoptOptDeleter
{
    void operator()(nlopt_opt opt) const
    {
        nlopt_destroy(opt);
    }
};

/// @brief nlopt_opt 的智能指针类型（析构时自动调用 nlopt_destroy）
using NLoptOptPtr = std::unique_ptr<std::remove_pointer<nlopt_opt>::type, NLoptOptDeleter>;

/// @brief 判断上下界是否表示无界
bool isNoBound(double bound)
{
    return !std::isfinite(bound) || std::abs(bound) >= kNoBound;
}

/// @brief 将问题的约束上下界转换为 NLopt 的约束行映射
/// @details 
/// - 等式约束（l == u）归入 equality 组，形式为 c(x) - l = 0
/// - 单边或双边有限的约束归入 inequality 组，形式为 c(x) - u <= 0 或 l - c(x) <= 0
/// - 其中双边约束会派生出两条不等式行
/// - 上下界都无界的约束不注册
errc_t buildConstraintRows(NLoptContext& ctx, NLPBounds& bounds)
{
    const size_t m = static_cast<size_t>(ctx.numConstraint_);
    if (bounds.constraint().lower().size() < m || bounds.constraint().upper().size() < m)
        return eErrorInvalidParam;

    ctx.constraintValues_.assign(m, 0.0);
    ctx.equality_.context_ = &ctx;
    ctx.inequality_.context_ = &ctx;
    ctx.equality_.rows_.clear();
    ctx.inequality_.rows_.clear();

    for (int i = 0; i < ctx.numConstraint_; ++i)
    {
        const double lower = bounds.constraint().lower()[static_cast<size_t>(i)];
        const double upper = bounds.constraint().upper()[static_cast<size_t>(i)];
        const bool hasLower = !isNoBound(lower);
        const bool hasUpper = !isNoBound(upper);

        if (hasLower && hasUpper && lower > upper)
            return eErrorInvalidParam;

        if (hasLower && hasUpper && lower == upper)
        {
            // l == u: 等式约束 c(x) - l = 0
            ctx.equality_.rows_.push_back({static_cast<size_t>(i), 1, -lower});
        }
        else
        {
            // 上界: c(x) - u <= 0；下界: l - c(x) <= 0
            if (hasUpper)
                ctx.inequality_.rows_.push_back({static_cast<size_t>(i), 1, -upper});
            if (hasLower)
                ctx.inequality_.rows_.push_back({static_cast<size_t>(i), -1, lower});
        }
    }

    return eNoError;
}

/// @brief 初始化约束雅可比非零元及其到 NLopt 约束梯度的映射
/// @note 必须在注册 NLopt 约束回调之前调用，准备好 jacobiValues_ 及各组 jacobiEntries_ 
errc_t initJacobiPattern(NLoptContext& ctx)
{
    ctx.equality_.jacobiEntries_.clear();
    ctx.inequality_.jacobiEntries_.clear();

    const int m = ctx.numConstraint_;
    const int n = ctx.numVariable_;
    if (m < 0 || n <= 0)
        return eErrorInvalidParam;

    // 原问题 Jacobian 的非零元坐标，顺序与 evalJacobi 的输出一致
    std::vector<int> jacobiRows;
    std::vector<int> jacobiCols;

    if (ctx.problem_->hasJacobiSparsity())
    {
        NLPJacInfo sparsity;
        errc_t rc = ctx.problem_->getJacobiSparsity(sparsity);
        if (rc != eNoError)
            return rc;
        if (sparsity.idxConstraint_.size() != sparsity.idxVariable_.size())
            return eErrorInvalidParam;

        jacobiRows = sparsity.idxConstraint_;
        jacobiCols = sparsity.idxVariable_;
        for (size_t k = 0; k < sparsity.idxConstraint_.size(); ++k)
        {
            const int row = jacobiRows[k];
            const int col = jacobiCols[k];
            if (row < 0 || row >= m || col < 0 || col >= n)
                return eErrorInvalidParam;
        }
    }
    else
    {
        // 未提供稀疏模式时，按行优先的稠密模式处理（与 Ipopt/SNOPT 适配器一致）
        jacobiRows.reserve(static_cast<size_t>(m) * static_cast<size_t>(n));
        jacobiCols.reserve(static_cast<size_t>(m) * static_cast<size_t>(n));
        for (int row = 0; row < m; ++row)
        {
            for (int col = 0; col < n; ++col)
            {
                jacobiRows.push_back(row);
                jacobiCols.push_back(col);
            }
        }
    }

    // 原约束索引 -> 由它派生的 NLopt 约束行（双边约束会派生两行）
    std::vector<std::vector<size_t>> equalityRows(static_cast<size_t>(m));
    std::vector<std::vector<size_t>> inequalityRows(static_cast<size_t>(m));
    for (size_t row = 0; row < ctx.equality_.rows_.size(); ++row)
        equalityRows[ctx.equality_.rows_[row].index_].push_back(row);
    for (size_t row = 0; row < ctx.inequality_.rows_.size(); ++row)
        inequalityRows[ctx.inequality_.rows_[row].index_].push_back(row);

    // 每个 NLopt 约束行 r 的梯度 = sign_ * 原约束 rows_[r].index_ 的雅可比行
    for (size_t index = 0; index < jacobiRows.size(); ++index)
    {
        const size_t rowRaw = static_cast<size_t>(jacobiRows[index]);
        const size_t column = static_cast<size_t>(jacobiCols[index]);
        for (size_t row : equalityRows[rowRaw])
            ctx.equality_.jacobiEntries_.push_back({row, column, index, ctx.equality_.rows_[row].sign_});
        for (size_t row : inequalityRows[rowRaw])
            ctx.inequality_.jacobiEntries_.push_back({row, column, index, ctx.inequality_.rows_[row].sign_});
    }

    ctx.jacobiValues_.assign(jacobiRows.size(), 0.0);
    return eNoError;
}

/// @brief NLopt 目标函数回调：转发到 NLPProblem::evalFitness / evalGradient
double nloptObjective(unsigned n, const double* x, double* grad, void* data)
{
    auto* ctx = static_cast<NLoptContext*>(data);
    NLPConstVector variables(x, n);
    NLPVector noConstraints{};
    double objective = 0.0;

    errc_t rc = ctx->problem_->evalFitness(variables, &objective, noConstraints);
    if (rc != eNoError)
    {
        ctx->forceStop();
        return 0.0;
    }

    if (grad != nullptr)
    {
        if (!ctx->problem_->hasGradient())
        {
            ctx->forceStop();
        }
        else
        {
            NLPVector gradView(grad, n);
            rc = ctx->problem_->evalGradient(variables, gradView);
            if (rc != eNoError)
            {
                ctx->forceStop();
            }
        }
    }
    return objective;
}

/// @brief NLopt 向量约束回调（等式组或不等式组）：转发到 evalFitness / evalJacobi
void nloptConstraints(unsigned m, double* result, unsigned n,
                         const double* x, double* grad, void* data)
{
    auto* group = static_cast<NLoptConstraintGroup*>(data);
    NLoptContext* ctx = group->context_;

    NLPConstVector variables(x, n);
    NLPVector constraintView(ctx->constraintValues_);
    errc_t rc = ctx->problem_->evalFitness(variables, nullptr, constraintView);
    if (rc != eNoError)
    {
        std::fill(result, result + m, 0.0);
        ctx->forceStop();
        return;
    }

    for (unsigned r = 0; r < m; ++r)
    {
        const NLoptConstraintRow& row = group->rows_[r];
        result[r] = row.sign_ * ctx->constraintValues_[row.index_] + row.offset_;
    }

    if (grad == nullptr)
        return;

    if (!ctx->problem_->hasJacobi())
    {
        ctx->forceStop();
        return;
    }

    // NLopt 的约束梯度按行主序存储：grad[r * n + j] = ∂result_r / ∂x_j
    std::fill(grad, grad + static_cast<size_t>(m) * static_cast<size_t>(n), 0.0);
    const int nnz = static_cast<int>(ctx->jacobiValues_.size());
    rc = ctx->problem_->evalJacobi(variables, ctx->numConstraint_, nnz, ctx->jacobiValues_.data());
    if (rc != eNoError)
    {
        ctx->forceStop();
        return;
    }

    for (const NLoptJacobiEntry& entry : group->jacobiEntries_)
    {
        grad[entry.row_ * n + entry.column_] = entry.sign_ * ctx->jacobiValues_[entry.index_];
    }
}

} // namespace

#endif

NLPNLoptSolver::NLPNLoptSolver()
{
}

NLPNLoptSolver::~NLPNLoptSolver()
{
}

std::string NLPNLoptSolver::name() const
{
    return "NLopt";
}

errc_t NLPNLoptSolver::solve(NLPProblem& prob, std::vector<double>& xopt)
{
#ifdef AST_WITH_NLOPT
    xopt.clear();

    NLPInfo info;
    errc_t rc = prob.getInfo(info);
    if (rc != eNoError)
        return rc;
    if (info.getNumObjective() != 1)
        return eErrorUnsupported;

    const int n = info.getNumVariable();
    const int m = info.getNumConstraint();
    if (m < 0 || n <= 0)
        return eErrorInvalidParam;

    // 解析导数齐全时用 SLSQP，否则用不需要导数的 COBYLA
    const bool hasAllDerivatives = prob.hasGradient() && (m == 0 || prob.hasJacobi());
    const nlopt_algorithm algorithm = hasAllDerivatives ? NLOPT_LD_SLSQP : NLOPT_LN_COBYLA;

    // 变量与约束上下界（先按维度准备好视图，getBounds 才会填入默认值）
    std::vector<double> xlow(static_cast<size_t>(n));
    std::vector<double> xupp(static_cast<size_t>(n));
    std::vector<double> clow(static_cast<size_t>(m));
    std::vector<double> cupp(static_cast<size_t>(m));
    NLPBounds bounds;
    bounds.variable().lower() = xlow;
    bounds.variable().upper() = xupp;
    bounds.constraint().lower() = clow;
    bounds.constraint().upper() = cupp;
    rc = prob.getBounds(bounds);
    if (rc != eNoError)
        return rc;

    // NLopt 用 ±HUGE_VAL 表示无界，这里把问题里的无界哨兵值替换掉
    for (int i = 0; i < n; ++i)
    {
        const size_t index = static_cast<size_t>(i);
        if (isNoBound(xlow[index]))
            xlow[index] = -HUGE_VAL;
        if (isNoBound(xupp[index]))
            xupp[index] = HUGE_VAL;
    }

    // 初始点：优先取问题的初值，否则取边界内的 0；NLopt 要求初始点必须在边界内
    std::vector<double> x(static_cast<size_t>(n), 0.0);
    if (prob.hasInitialGuess())
    {
        NLPVector variableView(x);
        if (prob.getInitialGuess(variableView) != eNoError)
            std::fill(x.begin(), x.end(), 0.0);
    }
    for (int i = 0; i < n; ++i)
    {
        const size_t index = static_cast<size_t>(i);
        if (x[index] < xlow[index])
            x[index] = xlow[index];
        if (x[index] > xupp[index])
            x[index] = xupp[index];
    }

    NLoptContext ctx;
    ctx.problem_ = &prob;
    ctx.numVariable_ = n;
    ctx.numConstraint_ = m;
    rc = buildConstraintRows(ctx, bounds);
    if (rc != eNoError)
        return rc;
    if (algorithm == NLOPT_LD_SLSQP
        && (!ctx.equality_.rows_.empty() || !ctx.inequality_.rows_.empty()))
    {
        rc = initJacobiPattern(ctx);
        if (rc != eNoError)
            return rc;
    }

    NLoptOptPtr optPtr(nlopt_create(algorithm, static_cast<unsigned>(n)));
    if (!optPtr)
        return eError;
    nlopt_opt opt = optPtr.get();
    ctx.opt_ = opt;

    if (nlopt_set_lower_bounds(opt, xlow.data()) != NLOPT_SUCCESS
        || nlopt_set_upper_bounds(opt, xupp.data()) != NLOPT_SUCCESS
        || nlopt_set_min_objective(opt, nloptObjective, &ctx) != NLOPT_SUCCESS)
        return eErrorInvalidParam;

    // 约束容差只用于 NLopt 判断收敛时是否可行
    constexpr double constraintTol = 1e-8;
    if (!ctx.equality_.rows_.empty())
    {
        std::vector<double> tol(ctx.equality_.rows_.size(), constraintTol);
        if (nlopt_add_equality_mconstraint(opt, static_cast<unsigned>(ctx.equality_.rows_.size()),
                                           nloptConstraints, &ctx.equality_, tol.data()) != NLOPT_SUCCESS)
            return eErrorInvalidParam;
    }
    if (!ctx.inequality_.rows_.empty())
    {
        std::vector<double> tol(ctx.inequality_.rows_.size(), constraintTol);
        if (nlopt_add_inequality_mconstraint(opt, static_cast<unsigned>(ctx.inequality_.rows_.size()),
                                             nloptConstraints, &ctx.inequality_, tol.data()) != NLOPT_SUCCESS)
            return eErrorInvalidParam;
    }

    constexpr double relTol = 1e-8;
    if (nlopt_set_xtol_rel(opt, relTol) != NLOPT_SUCCESS
        || nlopt_set_ftol_rel(opt, relTol) != NLOPT_SUCCESS)
        return eErrorInvalidParam;

    double optF = 0.0;
    const nlopt_result result = nlopt_optimize(opt, x.data(), &optF);
    switch (result)
    {
    case NLOPT_SUCCESS:
    case NLOPT_STOPVAL_REACHED:
    case NLOPT_FTOL_REACHED:
    case NLOPT_XTOL_REACHED:
        xopt.assign(x.begin(), x.end());
        return eNoError;
    case NLOPT_MAXEVAL_REACHED:
    case NLOPT_MAXTIME_REACHED:
        return eErrorMaxIter;
    case NLOPT_INVALID_ARGS:
        return eErrorInvalidParam;
    default:
        return eError;
    }
#else
    (void)prob;
    xopt.clear();
    return eErrorUnsupported;
#endif
}


AST_NAMESPACE_END

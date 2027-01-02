///
/// @file      NLPIpoptSolver.cpp
/// @brief     基于 Ipopt 的非线性规划求解器实现
/// @details   将 NLPProblem 适配为 Ipopt::TNLP：
///            - 目标/约束值、解析梯度、解析 Jacobian 通过 INLPProblem 接口转发给 Ipopt
///            - 问题未提供梯度或 Jacobian 时，使用 Ipopt 的有限差分选项补全
///            - 问题未提供 Hessian 接口，统一使用 Ipopt 的 limited-memory 拟牛顿近似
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

#include "NLPIpoptSolver.hpp"
#include "AstUtil/Logger.hpp"

#ifdef AST_WITH_IPOPT

#include "IpTNLP.hpp"
#include "IpIpoptApplication.hpp"
#include "IpJournalist.hpp"
#include "IpOptionsList.hpp"

#include <type_traits>

AST_NAMESPACE_BEGIN

namespace {

static_assert(std::is_same<Ipopt::Number, double>::value, "要求 Ipopt 以 double 作为 Number 编译");

/// @brief 将 Ipopt 的应用层返回状态转换为项目错误码
errc_t aConvertIpoptStatus(Ipopt::ApplicationReturnStatus status)
{
    switch (status)
    {
    case Ipopt::Solve_Succeeded:
    case Ipopt::Solved_To_Acceptable_Level:
        return eNoError;
    case Ipopt::Maximum_Iterations_Exceeded:
        return eErrorMaxIter;
    case Ipopt::Invalid_Problem_Definition:
    case Ipopt::Invalid_Option:
        return eErrorInvalidParam;
    default:
        return eError;
    }
}

/// @brief 将当前 print_level 应用到已初始化的 console journal
void aRefreshIpoptConsoleJournal(const Ipopt::SmartPtr<Ipopt::IpoptApplication>& app)
{
    Ipopt::Index printLevel = 0;
    app->Options()->GetIntegerValue("print_level", printLevel, "");

    Ipopt::SmartPtr<Ipopt::Journal> console = app->Jnlst()->GetJournal("console");
    if (!IsValid(console))
        return;

    const Ipopt::EJournalLevel level = static_cast<Ipopt::EJournalLevel>(printLevel);
    console->SetAllPrintLevels(level);
    console->SetPrintLevel(Ipopt::J_DBG, Ipopt::J_NONE);
}

/// @brief NLPProblem 到 Ipopt::TNLP 的适配器
class IpoptTNLP : public Ipopt::TNLP
{
public:
    using Index = Ipopt::Index;
    using Number = Ipopt::Number;
    using SolverReturn = Ipopt::SolverReturn;
    using IpoptData = Ipopt::IpoptData;
    using IpoptCalculatedQuantities = Ipopt::IpoptCalculatedQuantities;

    explicit IpoptTNLP(NLPProblem& problem)
        : problem_(problem)
    {
    }

    /// @name Ipopt::TNLP 接口
    /// @{
    bool get_nlp_info(Index& n, Index& m, Index& nnz_jac_g, Index& nnz_h_lag,
                      IndexStyleEnum& index_style) override;
    bool get_bounds_info(Index n, Number* x_l, Number* x_u,
                         Index m, Number* g_l, Number* g_u) override;
    bool get_starting_point(Index n, bool init_x, Number* x,
                            bool init_z, Number* z_L, Number* z_U,
                            Index m, bool init_lambda, Number* lambda) override;
    bool eval_f(Index n, const Number* x, bool new_x, Number& obj_value) override;
    bool eval_grad_f(Index n, const Number* x, bool new_x, Number* grad_f) override;
    bool eval_g(Index n, const Number* x, bool new_x, Index m, Number* g) override;
    bool eval_jac_g(Index n, const Number* x, bool new_x, Index m, Index nele_jac,
                    Index* iRow, Index* jCol, Number* values) override;
    bool eval_h(Index n, const Number* x, bool new_x, Number obj_factor, Index m,
                const Number* lambda, bool new_lambda, Index nele_hess,
                Index* iRow, Index* jCol, Number* values) override;
    void finalize_solution(SolverReturn status, Index n, const Number* x,
                           const Number* z_L, const Number* z_U, Index m,
                           const Number* g, const Number* lambda, Number obj_value,
                           const IpoptData* ip_data,
                           IpoptCalculatedQuantities* ip_cq) override;
    /// @}

    /// @brief 求解结束后的最优变量（finalize_solution 中保存）
    const std::vector<double>& optimalVariables() const { return xopt_; }

private:
    /// @brief 根据 INLPProblem 的稀疏模式（或默认稠密模式）构造 Jacobian 结构
    bool buildJacobianPattern();

    NLPProblem& problem_;
    NLPInfo info_{};
    std::vector<int> jacobiRows_{};
    std::vector<int> jacobiCols_{};
    std::vector<double> variableLower_{};
    std::vector<double> variableUpper_{};
    std::vector<double> xopt_{};
};

bool IpoptTNLP::buildJacobianPattern()
{
    jacobiRows_.clear();
    jacobiCols_.clear();

    const int m = info_.getNumConstraint();
    const int n = info_.getNumVariable();

    if (problem_.hasJacobiSparsity())
    {
        NLPJacInfo sparsity;
        const errc_t rc = problem_.getJacobiSparsity(sparsity);
        if (rc != eNoError)
        {
            aError(_("获取雅可比矩阵稀疏模式失败，错误码: %d"), rc);
            return false;
        }
        if (sparsity.idxConstraint_.size() != sparsity.idxVariable_.size())
        {
            aError(_("雅可比矩阵稀疏模式无效：行索引与列索引数量不一致"));
            return false;
        }

        const size_t nnz = sparsity.idxConstraint_.size();
        jacobiRows_.reserve(nnz);
        jacobiCols_.reserve(nnz);
        for (size_t k = 0; k < nnz; ++k)
        {
            const int row = sparsity.idxConstraint_[k];
            const int col = sparsity.idxVariable_[k];
            if (row < 0 || row >= m || col < 0 || col >= n)
            {
                aError(_("雅可比矩阵稀疏模式无效：索引 (%d, %d) 越界"), row, col);
                return false;
            }
            jacobiRows_.push_back(row);
            jacobiCols_.push_back(col);
        }
        return true;
    }

    // 问题未提供稀疏模式时，按约束行优先的稠密模式处理；
    // 若同时实现了 evalJacobi，则其输出顺序需与此模式一致
    jacobiRows_.reserve(static_cast<size_t>(m) * static_cast<size_t>(n));
    jacobiCols_.reserve(static_cast<size_t>(m) * static_cast<size_t>(n));
    for (int row = 0; row < m; ++row)
    {
        for (int col = 0; col < n; ++col)
        {
            jacobiRows_.push_back(row);
            jacobiCols_.push_back(col);
        }
    }
    return true;
}

bool IpoptTNLP::get_nlp_info(Index& n, Index& m, Index& nnz_jac_g, Index& nnz_h_lag,
                             IndexStyleEnum& index_style)
{
    const errc_t rc = problem_.getInfo(info_);
    if (rc != eNoError)
    {
        aError(_("获取非线性规划问题维数信息失败"));
        return false;
    }
    if (info_.getNumObjective() != 1)
    {
        aError(_("Ipopt 仅支持单目标非线性规划问题，当前目标个数为: %d"), info_.getNumObjective());
        return false;
    }
    if (info_.getNumVariable() <= 0)
    {
        aError(_("Ipopt 要求变量个数大于 0，当前变量个数为: %d"), info_.getNumVariable());
        return false;
    }

    if (!buildJacobianPattern())
        return false;

    n = static_cast<Index>(info_.getNumVariable());
    m = static_cast<Index>(info_.getNumConstraint());
    nnz_jac_g = static_cast<Index>(jacobiRows_.size());

    // 当前接口不提供 Hessian，求解时使用 limited-memory 拟牛顿近似
    nnz_h_lag = 0;
    index_style = Ipopt::TNLP::C_STYLE;
    return true;
}

bool IpoptTNLP::get_bounds_info(Index n, Number* x_l, Number* x_u,
                                 Index m, Number* g_l, Number* g_u)
{
    NLPBounds bounds;
    bounds.variable().lower().data_ = x_l;
    bounds.variable().lower().size_ = static_cast<size_t>(n);
    bounds.variable().upper().data_ = x_u;
    bounds.variable().upper().size_ = static_cast<size_t>(n);
    bounds.constraint().lower().data_ = g_l;
    bounds.constraint().lower().size_ = static_cast<size_t>(m);
    bounds.constraint().upper().data_ = g_u;
    bounds.constraint().upper().size_ = static_cast<size_t>(m);

    const errc_t rc = problem_.getBounds(bounds);
    if (rc != eNoError)
    {
        aError(_("获取变量与约束上下界失败"));
        return false;
    }

    variableLower_.assign(x_l, x_l + n);
    variableUpper_.assign(x_u, x_u + n);
    return true;
}

bool IpoptTNLP::get_starting_point(Index n, bool init_x, Number* x,
                                    bool init_z, Number* z_L, Number* z_U,
                                    Index m, bool init_lambda, Number* lambda)
{
    if (init_x)
    {
        NLPVector variableView(x, n);
        bool gotInitialGuess = false;
        if (problem_.hasInitialGuess())
        {
            gotInitialGuess = (problem_.getInitialGuess(variableView) == eNoError);
        }
        if (!gotInitialGuess)
        {
            // 问题未提供初值时，用变量上下界内的 0 或最近的边界点作为默认初值
            for (Index i = 0; i < n; ++i)
            {
                double value = 0.0;
                if (variableLower_.size() == static_cast<size_t>(n)
                    && variableUpper_.size() == static_cast<size_t>(n))
                {
                    if (value < variableLower_[i])
                        value = variableLower_[i];
                    if (value > variableUpper_[i])
                        value = variableUpper_[i];
                }
                x[i] = value;
            }
        }
    }

    // 问题接口暂不提供乘子初值，按 0 处理
    if (init_z)
    {
        for (Index i = 0; i < n; ++i)
        {
            z_L[i] = 0.0;
            z_U[i] = 0.0;
        }
    }
    if (init_lambda)
    {
        for (Index i = 0; i < m; ++i)
            lambda[i] = 0.0;
    }
    return true;
}

bool IpoptTNLP::eval_f(Index n, const Number* x, bool /*new_x*/, Number& obj_value)
{
    NLPConstVector variableView(x, n);
    NLPVector noConstraints;
    const errc_t rc = problem_.evalFitness(variableView, &obj_value, noConstraints);
    if (rc != eNoError)
    {
        aError(_("计算目标函数值失败，错误码: %d"), rc);
        return false;
    }
    return true;
}

bool IpoptTNLP::eval_grad_f(Index n, const Number* x, bool /*new_x*/, Number* grad_f)
{
    // 未实现解析梯度时，由 Ipopt 的 gradient_approximation=finite-difference-values 处理，
    // 正常情况下不会进入本函数
    if (!problem_.hasGradient())
    {
        aError(_("问题未实现目标函数梯度，且 Ipopt 的有限差分选项未生效"));
        return false;
    }

    NLPConstVector variableView(x, n);
    NLPVector gradView(grad_f, n);
    const errc_t rc = problem_.evalGradient(variableView, gradView);
    if (rc != eNoError)
    {
        aError(_("计算目标函数梯度失败，错误码: %d"), rc);
        return false;
    }
    return true;
}

bool IpoptTNLP::eval_g(Index n, const Number* x, bool /*new_x*/, Index m, Number* g)
{
    NLPConstVector variableView(x, n);
    NLPVector constraintView(g, m);
    const errc_t rc = problem_.evalFitness(variableView, nullptr, constraintView);
    if (rc != eNoError)
    {
        aError(_("计算约束函数值失败，错误码: %d"), rc);
        return false;
    }
    return true;
}

bool IpoptTNLP::eval_jac_g(Index n, const Number* x, bool /*new_x*/, Index m, Index nele_jac,
                            Index* iRow, Index* jCol, Number* values)
{
    if (values == nullptr)
    {
        const size_t nnz = jacobiRows_.size();
        if (static_cast<size_t>(nele_jac) != nnz)
        {
            aError(_("雅可比矩阵非零元个数不一致：Ipopt=%d，问题=%d"), static_cast<int>(nele_jac), static_cast<int>(nnz));
            return false;
        }
        for (size_t k = 0; k < nnz; ++k)
        {
            iRow[k] = static_cast<Index>(jacobiRows_[k]);
            jCol[k] = static_cast<Index>(jacobiCols_[k]);
        }
        return true;
    }

    // 未实现解析 Jacobian 时，由 Ipopt 的 jacobian_approximation=finite-difference-values处理，
    // 正常情况下 Ipopt 只会用 values==nullptr 调用本函数获取结构
    if (!problem_.hasJacobi())
    {
        aError(_("问题未实现雅可比矩阵，且 Ipopt 的有限差分选项未生效"));
        return false;
    }

    NLPConstVector variableView(x, n);
    const errc_t rc = problem_.evalJacobi(variableView, m, nele_jac, values);
    if (rc != eNoError)
    {
        aError(_("计算雅可比矩阵失败，错误码: %d"), rc);
        return false;
    }
    return true;
}

bool IpoptTNLP::eval_h(Index /*n*/, const Number* /*x*/, bool /*new_x*/, Number /*obj_factor*/,
                        Index /*m*/, const Number* /*lambda*/, bool /*new_lambda*/,
                        Index /*nele_hess*/, Index* /*iRow*/, Index* /*jCol*/, Number* /*values*/)
{
    // 当前接口不提供 Hessian，求解时使用 limited-memory 拟牛顿近似
    return false;
}

void IpoptTNLP::finalize_solution(SolverReturn /*status*/, Index n, const Number* x,
                                   const Number* /*z_L*/, const Number* /*z_U*/, Index /*m*/,
                                   const Number* /*g*/, const Number* /*lambda*/,
                                   Number /*obj_value*/, const IpoptData* /*ip_data*/,
                                   IpoptCalculatedQuantities* /*ip_cq*/)
{
    xopt_.clear();
    if (x != nullptr && n > 0)
        xopt_.assign(x, x + n);
}

} // namespace

NLPIpoptSolver::NLPIpoptSolver()
    : app_(IpoptApplicationFactory())
{
    // 默认静默，可通过 setVerbose(true) 或 print_level 选项开启输出
    if (IsValid(app_))
    {
        app_->Options()->SetIntegerValue("print_level", 0);
        // sb 是 Ipopt 的隐藏选项，用于跳过 Ipopt 版权 banner
        app_->Options()->SetStringValue("sb", "yes");
    }
}

NLPIpoptSolver::~NLPIpoptSolver() = default;

std::string NLPIpoptSolver::name() const
{
    return "ipopt";
}

errc_t NLPIpoptSolver::setVerbose(bool verbose)
{
    if (!IsValid(app_))
        return eErrorNotInit;
    return app_->Options()->SetIntegerValue("print_level", verbose ? 5 : 0)
               ? eNoError : eErrorInvalidParam;
}

errc_t NLPIpoptSolver::setOptionInt(StringView option, int value)
{
    if (option.empty() || !IsValid(app_))
        return eErrorInvalidParam;
    const std::string name(option);
    return app_->Options()->SetIntegerValue(name, static_cast<Ipopt::Index>(value))
               ? eNoError : eErrorInvalidParam;
}

errc_t NLPIpoptSolver::getOptionInt(StringView option, int& value)
{
    if (option.empty() || !IsValid(app_))
        return eErrorInvalidParam;
    const std::string name(option);
    const Ipopt::SmartPtr<const Ipopt::RegisteredOption> registered =
        app_->RegOptions()->GetOption(name);
    if (!IsValid(registered))
        return eErrorNotFound;
    if (registered->Type() != Ipopt::OT_Integer)
        return eErrorInvalidParam;

    Ipopt::Index indexValue = 0;
    // 返回 false 表示选项未显式设置，此时 indexValue 已被填入注册默认值
    app_->Options()->GetIntegerValue(name, indexValue, "");
    value = static_cast<int>(indexValue);
    return eNoError;
}

errc_t NLPIpoptSolver::setOptionReal(StringView option, double value)
{
    if (option.empty() || !IsValid(app_))
        return eErrorInvalidParam;
    const std::string name(option);
    return app_->Options()->SetNumericValue(name, static_cast<Ipopt::Number>(value))
               ? eNoError : eErrorInvalidParam;
}

errc_t NLPIpoptSolver::getOptionReal(StringView option, double& value)
{
    if (option.empty() || !IsValid(app_))
        return eErrorInvalidParam;
    const std::string name(option);
    const Ipopt::SmartPtr<const Ipopt::RegisteredOption> registered =
        app_->RegOptions()->GetOption(name);
    if (!IsValid(registered))
        return eErrorNotFound;
    if (registered->Type() != Ipopt::OT_Number)
        return eErrorInvalidParam;

    Ipopt::Number numberValue = 0.0;
    // 返回 false 表示选项未显式设置，此时 numberValue 已被填入注册默认值
    app_->Options()->GetNumericValue(name, numberValue, "");
    value = static_cast<double>(numberValue);
    return eNoError;
}

errc_t NLPIpoptSolver::solve(NLPProblem& prob, std::vector<double>& xopt)
{
    xopt.clear();
    if (!IsValid(app_))
        return eErrorNotInit;

    Ipopt::SmartPtr<IpoptTNLP> nlp = new IpoptTNLP(prob);

    Ipopt::SmartPtr<Ipopt::OptionsList> options = app_->Options();
    const char* gradientApproximation = prob.hasGradient() ? "exact" : "finite-difference-values";
    const char* jacobianApproximation = prob.hasJacobi() ? "exact" : "finite-difference-values";
    bool optionsOk = true;
    // 当前 INLPProblem 接口没有 Hessian，使用 Ipopt 的 limited-memory 拟牛顿近似
    optionsOk &= options->SetStringValue("hessian_approximation", "limited-memory");
    optionsOk &= options->SetStringValue("gradient_approximation", gradientApproximation);
    optionsOk &= options->SetStringValue("jacobian_approximation", jacobianApproximation);
    if (!optionsOk)
    {
        aError(_("设置 Ipopt 选项失败：当前 Ipopt 版本可能不支持梯度/雅可比有限差分选项"));
        return eErrorUnsupported;
    }

    if (!initialized_)
    {
        Ipopt::ApplicationReturnStatus initStatus = app_->Initialize();
        if (initStatus != Ipopt::Solve_Succeeded)
        {
            aError(_("初始化 Ipopt 失败，返回状态码: %d"), static_cast<int>(initStatus));
            return aConvertIpoptStatus(initStatus);
        }
        initialized_ = true;
    }
    else
    {
        // Ipopt 只在初始化时把 print_level 应用到 journal，后续求解前同步一次
        aRefreshIpoptConsoleJournal(app_);
    }

    Ipopt::ApplicationReturnStatus status = app_->OptimizeTNLP(nlp);
    if (status == Ipopt::Solve_Succeeded || status == Ipopt::Solved_To_Acceptable_Level)
    {
        xopt = nlp->optimalVariables();
        return eNoError;
    }

    aError(_("Ipopt 求解失败，返回状态码: %d"), static_cast<int>(status));
    return aConvertIpoptStatus(status);
}

AST_NAMESPACE_END

#endif

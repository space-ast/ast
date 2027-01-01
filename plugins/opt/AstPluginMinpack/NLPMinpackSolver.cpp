///
/// @file      NLPMinpackSolver.cpp
/// @brief     基于 MINPACK 的非线性方程组求解器实现
/// @details   仅支持无目标函数、无不等式约束、无边界限制且方程数等于未知数的方程组，
///            直接调用 cminpack 的 hybrd1 求解 F(x)=0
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

#include "NLPMinpackSolver.hpp"
#include "AstOpt/NLPProblem.hpp"
#include "AstUtil/Logger.hpp"

#ifdef AST_WITH_CMINPACK
#include <cminpack.h>
#endif

#include <cmath>
#include <limits>
#include <vector>

AST_NAMESPACE_BEGIN

#ifdef AST_WITH_CMINPACK
namespace {

/// @brief hybrd1 残差回调：fvec = constraints(x)
int hybrdCallback(void* p, int n, const double* x, double* fvec, int iflag)
{
    // iflag == 0 表示本次调用只用于打印/观察迭代信息，不需要计算残差
    // 虽然 hybrd1 内部固定 nprint = 0，不会触发该分支，但这里按通用 hybrd 回调约定处理
    if (iflag == 0)
        return 0;

    NLPProblem* problem = static_cast<NLPProblem*>(p);

    NLPConstVector variables(x, static_cast<size_t>(n));
    NLPVector constraints(fvec, static_cast<size_t>(n));
    const errc_t rc = problem->evalFitness(variables, nullptr, constraints);
    if (rc != eNoError)
        return -1;
    return 0;
}

} // namespace
#endif

NLPMinpackSolver::NLPMinpackSolver()
{
}

NLPMinpackSolver::~NLPMinpackSolver()
{
}

std::string NLPMinpackSolver::name() const
{
    return "minpack";
}

errc_t NLPMinpackSolver::setOptionReal(StringView option, double value)
{
    if (option == "tol")
        return setTol(value);
    return eErrorNotFound;
}

errc_t NLPMinpackSolver::setTol(double tol)
{
    if (!std::isfinite(tol) || tol <= 0.0)
        return eErrorInvalidParam;
    tol_ = tol;
    return eNoError;
}

errc_t NLPMinpackSolver::getOptionReal(StringView option, double& value)
{
    if (option == "tol")
    {
        value = tol_;
        return eNoError;
    }
    return eErrorNotFound;
}

errc_t NLPMinpackSolver::solve(NLPProblem& prob, std::vector<double>& xopt)
{
    xopt.clear();
#ifdef AST_WITH_CMINPACK
    NLPInfo info;
    errc_t rc = prob.getInfo(info);
    if (rc != eNoError)
        return rc;

    const int n = info.getNumVariable();
    const int m = info.getNumConstraintEq();
    if (n <= 0)
        return eErrorInvalidParam;

    // 仅支持无目标、无不等式约束且方程数等于未知数的非线性方程组
    if (info.getNumObjective() != 0 || info.getNumConstraintIneq() != 0 || m != n)
    {
        aWarning(_("MINPACK 只支持等式约束数与变量数相等的非线性方程组"));
        return eErrorUnsupported;
    }
    if(prob.hasBounds())
    {
        aWarning(_("MINPACK 不支持带边界或非零等式目标值的问题"));
        return eErrorUnsupported;
    }

    // 工作区长度 n*(3n+13)/2；使用无符号宽类型计算，避免乘加过程溢出 int
    const unsigned long long n64 = static_cast<unsigned long long>(n);
    const unsigned long long lwa64 = n64 * (3ULL * n64 + 13ULL) / 2ULL;
    if (lwa64 > static_cast<unsigned long long>(std::numeric_limits<int>::max()))
    {
        aWarning(_("MINPACK 问题维数过大，工作区长度超出 int 范围"));
        return eErrorInvalidParam;
    }
    const int lwa = static_cast<int>(lwa64);

    std::vector<double> x(static_cast<size_t>(n), 0.0);
    if (prob.hasInitialGuess())
    {
        NLPVector initialView(x);
        rc = prob.getInitialGuess(initialView);
        if (rc != eNoError)
            return rc;
        for (int i = 0; i < n; ++i)
        {
            if (!std::isfinite(x[static_cast<size_t>(i)]))
                return eErrorInvalidParam;
        }
    }

    std::vector<double> fvec(static_cast<size_t>(n), 0.0);
    std::vector<double> wa(static_cast<size_t>(lwa), 0.0);

    const int infoCode = hybrd1(&hybrdCallback, &prob, n, x.data(), fvec.data(), tol_,
                                wa.data(), lwa);

    // hybrd1 返回码 infoCode 的含义：
    //   0: 输入参数非法（如 n <= 0、tol < 0 或 lwa 过小）
    //   1: 收敛，算法估计 x 与解的相对误差不超过 tol
    //   2: 函数调用次数达到 200*(n+1)
    //   3: tol 过小，无法继续改善近似解
    //   4: 迭代没有取得良好进展（cminpack 将 hybrd 的 info=5 也归并为此值）
    //  <0: 回调终止了求解（本实现中 evalFitness 失败时回调返回 -1）
    switch (infoCode)
    {
    case 1:   // 收敛
        xopt = x;
        return eNoError;
    case 2:   // 函数调用次数耗尽
        return eErrorMaxIter;
    case 0:   // 输入参数非法
        return eErrorInvalidParam;
    default:  // 3、4 未收敛，或回调返回负值
        return eError;
    }
#else
    (void)prob;
    aWarning(_("MINPACK 包未启用"));
    return eErrorUnsupported;
#endif
}

AST_NAMESPACE_END

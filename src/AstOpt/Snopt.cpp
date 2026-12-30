///
/// @file      Snopt.cpp
/// @brief
/// @details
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

#include "Snopt.hpp"
#include "SnoptAPI.hpp"
#include "NLPProblem.hpp"
#include "NLPTypes.hpp"
#include "AstUtil/Logger.hpp"
#include "AstUtil/StringView.hpp"
#include "snopt_ast.h"
#include <algorithm>
#include <cstring>
#include <cassert>

AST_NAMESPACE_BEGIN

namespace {

/// @brief SNOPT 要求的初始工作区最小长度
constexpr long int kMinWorkspaceSize = 500;

/// @brief SNOPT 选项字符串的最大长度（snGet*）
constexpr size_t kMaxOptionBufferLength = 72;

/// @brief SNOPT 选项关键字的最大长度（snSeti、snSetr 会将值追加到关键字之后）
constexpr size_t kMaxOptionKeywordLength = 55;

/// @brief SNOPT 默认的无穷大边界
constexpr double kInfiniteBound = 1.0e20;

using snoptproto::integer;
using snoptproto::doublereal;
using snoptproto::ftnlen;

/// @brief 由原始数组构造 NLPVector 视图
NLPVector makeView(double* data, int size)
{
    NLPVector view;
    view.data_ = data;
    view.size_ = static_cast<size_t>(size);
    return view;
}

/// @brief usrfun 回调需要的上下文
struct SnoptContext
{
    NLPProblem* problem{};
    int numVariable{};
    int numConstraint{};
    int nnzJacobi{};
    errc_t error{eNoError};
};

/// @brief SNOPT usrfun 回调：计算目标函数、约束及其导数
int SnoptUsrFun(integer* status, integer* n, doublereal x[],
                integer* needF, integer* neF, doublereal F[],
                integer* needG, integer* neG, doublereal G[],
                char* cu, integer* lencu,
                integer* iu, integer* leniu,
                doublereal ru[], integer* lenru)
{
    (void)n;
    (void)neF;
    (void)neG;
    (void)lencu;
    (void)iu;
    (void)leniu;
    (void)ru;
    (void)lenru;

    auto* context = reinterpret_cast<SnoptContext*>(cu);
    NLPProblem* problem = context->problem;
    NLPVector variableView = makeView(x, context->numVariable);

    if (*needF > 0)
    {
        double objective = 0.0;
        NLPVector constraintView = makeView(F + 1, context->numConstraint);
        const errc_t rc = problem->evalFitness(variableView, &objective, constraintView);
        if (rc != eNoError)
        {
            context->error = rc;
            *status = -2;
            return 0;
        }
        F[0] = objective;
    }

    if (*needG > 0)
    {
        if (problem->hasGradient())
        {
            NLPVector gradView = makeView(G, context->numVariable);
            const errc_t rc = problem->evalGradient(variableView, gradView);
            if (rc != eNoError)
            {
                context->error = rc;
                *status = -2;
                return 0;
            }
        }
        if (problem->hasJacobi())
        {
            const errc_t rc = problem->evalJacobi(
                variableView, context->numConstraint, context->nnzJacobi,
                G + context->numVariable);
            if (rc != eNoError)
            {
                context->error = rc;
                *status = -2;
                return 0;
            }
        }
    }

    return 0;
}

/// @brief 将 SNOPT 的退出码转换为项目错误码
errc_t convertSnoptInfo(integer info)
{
    switch (info)
    {
    case 1:  // 满足最优性条件
    case 2:  // 找到可行解（尚未满足最优性条件）
        return eNoError;
    case 31: // 迭代次数达到上限（Iterations limit）
    case 32: // 主迭代次数达到上限（Major iterations limit）
    case 33: // 超基变量上限太小（Superbasics limit is too small）
        return eErrorMaxIter;
    case 91: // 输入参数无效（Invalid input argument）
    case 92: // 基文件维数与当前问题不匹配（Basis file dimensions do not match this problem）
        return eErrorInvalidParam;
    // 其他 SNOPT 退出码：
    //   3     未达到要求的精度
    //   11    线性约束不可行
    //   12    线性等式约束不可行
    //   13    非线性不可行量已最小化
    //   14    不可行量已最小化
    //   21    目标函数无界
    //   22    达到约束违反量上限
    //   41    当前点无法进一步改进
    //   42    基矩阵奇异
    //   43    无法满足一般约束
    //   44    零空间基矩阵病态
    //   51    目标函数导数不正确
    //   52    约束导数不正确
    //   61    首个可行点处函数未定义
    //   62    初始点处函数未定义
    //   63    无法继续进入函数未定义区域
    //   71    在函数求值期间被终止
    //   74    被监视程序终止
    //   81    工作区至少需要 500 个元素
    //   82    字符工作区不足
    //   83    整数工作区不足
    //   84    实数工作区不足
    //   141   基本变量个数错误
    //   142   基矩阵包内部错误
    default:
        return eError;
    }
}

} // namespace

const char* Snopt::InfoMessage(long int info)
{
    switch (info)
    {
    // 成功完成 Finished successfully
    case 1:   return _("满足最优性条件");                   // optimality conditions satisfied
    case 2:   return _("找到可行解（尚未满足最优性条件）");  // feasible point found
    case 3:   return _("未达到要求的精度");                 // requested accuracy could not be achieved
    // 问题似乎不可行 The problem appears to be infeasible
    case 11:  return _("线性约束不可行");                   // infeasible linear constraints
    case 12:  return _("线性等式约束不可行");               // infeasible linear equalities
    case 13:  return _("非线性不可行量已最小化");           // nonlinear infeasibilities minimized
    case 14:  return _("不可行量已最小化");                 // infeasibilities minimized
    // 问题似乎无界 The problem appears to be unbounded
    case 21:  return _("目标函数无界");                     // unbounded objective
    case 22:  return _("达到约束违反量上限");               // constraint violation limit reached
    // 资源限制错误 Resource limit error
    case 31:  return _("迭代次数达到上限");                 // iteration limit reached
    case 32:  return _("主迭代次数达到上限");               // major iteration limit reached
    case 33:  return _("超基变量上限太小");                 // the superbasics limit is too small
    // 遇到数值困难后终止 Terminated after numerical difficulties
    case 41:  return _("当前点无法进一步改进");             // current point cannot be improved
    case 42:  return _("基矩阵奇异");                       // singular basis
    case 43:  return _("无法满足一般约束");                 // cannot satisfy the general constraints
    case 44:  return _("零空间基矩阵病态");                 // ill-conditioned null-space basis
    // 用户提供函数出错 Error in the user-supplied functions
    case 51:  return _("目标函数导数不正确");               // incorrect objective derivatives
    case 52:  return _("约束导数不正确");                   // incorrect constraint derivatives
    // 用户提供函数未定义 Undefined user-supplied functions
    case 61:  return _("首个可行点处函数未定义");           // undefined function at the first feasible point
    case 62:  return _("初始点处函数未定义");               // undefined function at the initial point
    case 63:  return _("无法继续进入函数未定义区域");       // unable to proceed into undefined region
    // 用户请求终止 User requested termination
    case 71:  return _("在函数求值期间被终止");             // terminated during function evaluation
    case 74:  return _("被监视程序终止");                   // terminated from monitor routine
    // 分配的存储空间不足 Insufficient storage allocated
    case 81:  return _("工作区至少需要 500 个元素");        // work arrays must have at least 500 elements
    case 82:  return _("字符工作区不足");                   // not enough character storage
    case 83:  return _("整数工作区不足");                   // not enough integer storage
    case 84:  return _("实数工作区不足");                   // not enough real storage
    // 输入参数超出范围 Input arguments out of range
    case 91:  return _("输入参数无效");                     // invalid input argument
    case 92:  return _("基文件维数与当前问题不匹配");        // basis file dimensions do not match this problem
    // 系统错误 System error
    case 141: return _("基本变量个数错误");                 // wrong number of basic variables
    case 142: return _("基矩阵包内部错误");                 // error in basis package
    default:  return _("未知的 SNOPT 退出码");              // unknown SNOPT exit code
    }
}

Snopt::Snopt(NLPProblem &problem)
    :problem_{problem}
{
    init();
}

Snopt::~Snopt()
{
    delete[] cw_;
    delete[] iw_;
    delete[] rw_;
}


void Snopt::reserve(integer lencw, integer leniw, integer lenrw)
{
    if(lencw > this->lencw_)
    {
        char* newCw = new char[8 * lencw];
        std::memcpy(newCw, cw_, static_cast<size_t>(8 * this->lencw_) * sizeof(char));
        delete[] cw_;
        cw_ = newCw;
        this->lencw_ = lencw;
        setOptionInt("Total character workspace", static_cast<int>(lencw));
    }
    if(leniw > this->leniw_)
    {
        long int* newIw = new long int[leniw];
        std::memcpy(newIw, iw_, static_cast<size_t>(this->leniw_) * sizeof(long int));
        delete[] iw_;
        iw_ = newIw;
        this->leniw_ = leniw;
        setOptionInt("Total integer workspace", static_cast<int>(leniw));
    }
    if(lenrw > this->lenrw_)
    {
        double* newRw = new double[lenrw];
        std::memcpy(newRw, rw_, static_cast<size_t>(this->lenrw_) * sizeof(double));
        delete[] rw_;
        rw_ = newRw;
        this->lenrw_ = lenrw;
        setOptionInt("Total real workspace", static_cast<int>(lenrw));
    }
}

errc_t Snopt::setOptionInt(StringView option, int value)
{
    assert(api_ != nullptr);

    long int snoptValue = value;
    long int iprint = 0;   // Print 输出单元号；0 表示不输出选项设置信息
    long int isumm = 0;    // Summary/错误输出单元号；0 表示不输出
    long int errors = 0;   // 累计错误数，调用前应为 0
    long int bufferLen = static_cast<long int>(option.size());
    long int cwlen = 8 * lencw_;
    api_->snseti_(const_cast<char*>(option.data()), &snoptValue, &iprint, &isumm, &errors,
                  cw_, &lencw_, iw_, &leniw_, rw_, &lenrw_, bufferLen, cwlen);
    return errors == 0 ? eNoError : eErrorInvalidParam;
}

errc_t Snopt::setOptionReal(StringView option, double value)
{
    assert(api_ != nullptr);

    double snoptValue = value;
    long int iprint = 0;   // Print 输出单元号；0 表示不输出选项设置信息
    long int isumm = 0;    // Summary/错误输出单元号；0 表示不输出
    long int errors = 0;   // 累计错误数，调用前应为 0
    long int bufferLen = static_cast<long int>(option.size());
    long int cwlen = 8 * lencw_;
    api_->snsetr_(const_cast<char*>(option.data()), &snoptValue, &iprint, &isumm, &errors,
                  cw_, &lencw_, iw_, &leniw_, rw_, &lenrw_, bufferLen, cwlen);
    return errors == 0 ? eNoError : eErrorInvalidParam;
}

errc_t Snopt::getOptionInt(StringView option, int& value)
{
    assert(api_ != nullptr);

    long int snoptValue = 0;
    long int errors = 0;
    long int bufferLen = static_cast<long int>(option.size());
    long int cwlen = 8 * lencw_;
    api_->sngeti_(const_cast<char*>(option.data()), &snoptValue, &errors,
                  cw_, &lencw_, iw_, &leniw_, rw_, &lenrw_, bufferLen, cwlen);
    if (errors != 0)
        return eErrorInvalidParam;
    value = static_cast<int>(snoptValue);
    return eNoError;
}

errc_t Snopt::getOptionReal(StringView option, double& value)
{
    assert(api_ != nullptr);

    double snoptValue = 0.0;
    long int errors = 0;
    long int bufferLen = static_cast<long int>(option.size());
    long int cwlen = 8 * lencw_;
    api_->sngetr_(const_cast<char*>(option.data()), &snoptValue, &errors,
                  cw_, &lencw_, iw_, &leniw_, rw_, &lenrw_, bufferLen, cwlen);
    if (errors != 0)
        return eErrorInvalidParam;
    value = snoptValue;
    return eNoError;
}

errc_t Snopt::solve(std::vector<double>& xopt)
{
    xopt.clear();
    if (!initialized_ || !api_ || !api_->isLoaded())
        return eErrorNotInit;

    NLPProblem& prob = problem_;
    NLPInfo info;
    errc_t rc = prob.getInfo(info);
    if (rc != eNoError)
    {
        aError(_("获取非线性规划问题维数信息失败"));
        return rc;
    }
    if (info.getNumObjective() != 1)
    {
        aError(_("SNOPT 仅支持单目标非线性规划问题，当前目标个数为: %d"), info.getNumObjective());
        return eErrorUnsupported;
    }
    const int n = info.getNumVariable();
    const int m = info.getNumConstraint();
    if (n <= 0)
    {
        aError(_("SNOPT 要求变量个数大于 0，当前变量个数为: %d"), n);
        return eErrorInvalidParam;
    }
    const long int nf = static_cast<long int>(m) + 1;    // 目标函数 + 约束

    // 变量及约束上下界
    std::vector<double> xlow(static_cast<size_t>(n));
    std::vector<double> xupp(static_cast<size_t>(n));
    std::vector<double> flow(static_cast<size_t>(nf));
    std::vector<double> fupp(static_cast<size_t>(nf));
    NLPBounds bounds;
    bounds.variable().lower().data_ = xlow.data();
    bounds.variable().lower().size_ = static_cast<size_t>(n);
    bounds.variable().upper().data_ = xupp.data();
    bounds.variable().upper().size_ = static_cast<size_t>(n);
    bounds.constraint().lower().data_ = flow.data() + 1;
    bounds.constraint().lower().size_ = static_cast<size_t>(m);
    bounds.constraint().upper().data_ = fupp.data() + 1;
    bounds.constraint().upper().size_ = static_cast<size_t>(m);
    rc = prob.getBounds(bounds);
    if (rc != eNoError)
    {
        aError(_("获取变量与约束上下界失败，错误码: %d"), rc);
        return rc;
    }
    flow[0] = -kInfiniteBound;    // 目标函数行不加边界
    fupp[0] = kInfiniteBound;

    // 初始猜测
    std::vector<double> x(static_cast<size_t>(n), 0.0);
    bool gotInitialGuess = false;
    if (prob.hasInitialGuess())
    {
        NLPVector variableView = makeView(x.data(), n);
        gotInitialGuess = (prob.getInitialGuess(variableView) == eNoError);
    }
    if (!gotInitialGuess)
    {
        for (int i = 0; i < n; ++i)
        {
            double value = 0.0;
            if (value < xlow[i])
                value = xlow[i];
            if (value > xupp[i])
                value = xupp[i];
            x[i] = value;
        }
    }

    // 构造 Jacobian 稀疏结构：目标行稠密，约束行使用问题提供的稀疏模式，否则按稠密处理
    std::vector<integer> iGfun;
    std::vector<integer> jGvar;
    int nnzConstraint = 0;
    if (prob.hasJacobiSparsity())
    {
        NLPJacInfo sparsity;
        rc = prob.getJacobiSparsity(sparsity);
        if (rc != eNoError)
        {
            aError(_("获取雅可比矩阵稀疏模式失败，错误码: %d"), rc);
            return rc;
        }
        if (sparsity.idxConstraint_.size() != sparsity.idxVariable_.size())
        {
            aError(_("雅可比矩阵稀疏模式无效：行索引与列索引数量不一致"));
            return eErrorInvalidParam;
        }
        nnzConstraint = static_cast<int>(sparsity.idxConstraint_.size());
        iGfun.reserve(static_cast<size_t>(n) + static_cast<size_t>(nnzConstraint));
        jGvar.reserve(static_cast<size_t>(n) + static_cast<size_t>(nnzConstraint));
        for (int col = 0; col < n; ++col)
        {
            iGfun.push_back(1);              // 目标函数在 F 中的行号（1-based）
            jGvar.push_back(col + 1);
        }
        for (int k = 0; k < nnzConstraint; ++k)
        {
            const int row = sparsity.idxConstraint_[static_cast<size_t>(k)];
            const int col = sparsity.idxVariable_[static_cast<size_t>(k)];
            if (row < 0 || row >= m || col < 0 || col >= n)
            {
                aError(_("雅可比矩阵稀疏模式无效：索引 (%d, %d) 越界"), row, col);
                return eErrorInvalidParam;
            }
            iGfun.push_back(row + 2);        // 约束在 F 中的行号（1-based）
            jGvar.push_back(col + 1);
        }
    }
    else
    {
        nnzConstraint = m * n;
        iGfun.reserve(static_cast<size_t>(n) + static_cast<size_t>(nnzConstraint));
        jGvar.reserve(static_cast<size_t>(n) + static_cast<size_t>(nnzConstraint));
        for (int col = 0; col < n; ++col)
        {
            iGfun.push_back(1);
            jGvar.push_back(col + 1);
        }
        for (int row = 0; row < m; ++row)
        {
            for (int col = 0; col < n; ++col)
            {
                iGfun.push_back(row + 2);
                jGvar.push_back(col + 1);
            }
        }
    }
    const long int neG = static_cast<long int>(iGfun.size());
    const long int lenG = neG;

    {
        // 按实际的 neG 重新估算工作区需求并扩容
        long int nxname = 1;
        long int nfname = 1;
        long int nfMemo = nf;
        long int nMemo = static_cast<long int>(n);
        long int nea = 0;
        long int neg = neG;
        long int memoInfo = 0;
        long int mincw = lencw_;
        long int miniw = leniw_;
        long int minrw = lenrw_;
        long int cwlen = 8 * lencw_;
        api_->snmema_(&memoInfo, &nfMemo, &nMemo, &nxname, &nfname, &nea, &neg,
                      &mincw, &miniw, &minrw,
                      cw_, &lencw_, iw_, &leniw_, rw_, &lenrw_, cwlen);
        reserve(mincw, miniw, minrw);
    }

    const bool hasAllDerivatives = prob.hasGradient() && prob.hasJacobi();
    rc = setOptionInt("Derivative option", hasAllDerivatives ? 1 : 0);
    if (rc != eNoError)
    {
        aError(_("设置 SNOPT 选项失败: Derivative option"));
        return rc;
    }

    SnoptContext context;
    context.problem = &prob;
    context.numVariable = n;
    context.numConstraint = m;
    context.nnzJacobi = nnzConstraint;

    // 线性部分为空，所有 Jacobian 元素作为非线性部分 G 提供
    integer iAfun[1] = {0};
    integer jAvar[1] = {0};
    doublereal A[1] = {0.0};
    integer lenA = 1;
    integer nea = 0;
    integer lenGValue = lenG;
    integer neGValue = neG;

    // 变量及问题函数状态
    std::vector<integer> xstate(static_cast<size_t>(n), 0);
    std::vector<double> xmul(static_cast<size_t>(n), 0.0);
    std::vector<double> F(static_cast<size_t>(nf), 0.0);
    std::vector<integer> Fstate(static_cast<size_t>(nf), 0);
    std::vector<double> Fmul(static_cast<size_t>(nf), 0.0);

    integer start = 0;              // 冷启动
    integer nValue = n;
    integer nfValue = nf;
    integer nxname = 1;
    integer nfname = 1;
    integer objRow = 1;             // 目标函数在 F 中的行号（1-based）
    double objAdd = 0.0;
    char probName[] = "SPACEOPT";
    integer probNameLen = static_cast<integer>(sizeof(probName) - 1);
    char xnames[8] = {};
    char fnames[8] = {};
    integer xnamesLen = static_cast<integer>(sizeof(xnames));
    integer fnamesLen = static_cast<integer>(sizeof(fnames));
    integer infoValue = 0;
    integer mincw = lencw_;
    integer miniw = leniw_;
    integer minrw = lenrw_;
    integer nSuperbasics = 0;
    integer nInf = 0;
    double sInf = 0.0;
    integer lencu = static_cast<integer>(sizeof(SnoptContext));
    ftnlen cuLen = static_cast<ftnlen>(sizeof(SnoptContext));
    integer leniu = 0;
    integer lenru = 0;
    ftnlen cwlen = static_cast<ftnlen>(8 * lencw_);

    api_->snopta_(&start, &nfValue, &nValue, &nxname, &nfname,
                  &objAdd, &objRow, probName, SnoptUsrFun,
                  iAfun, jAvar, &lenA, &nea, A,
                  iGfun.data(), jGvar.data(), &lenGValue, &neGValue,
                  xlow.data(), xupp.data(), xnames,
                  flow.data(), fupp.data(), fnames,
                  x.data(), xstate.data(), xmul.data(),
                  F.data(), Fstate.data(), Fmul.data(),
                  &infoValue, &mincw, &miniw, &minrw,
                  &nSuperbasics, &nInf, &sInf,
                  reinterpret_cast<char*>(&context), &lencu,
                  nullptr, &leniu, nullptr, &lenru,
                  cw_, &lencw_, iw_, &leniw_, rw_, &lenrw_,
                  probNameLen, xnamesLen, fnamesLen, cuLen, cwlen);

    if (context.error != eNoError)
        return context.error;

    const errc_t result = convertSnoptInfo(infoValue);
    if (result != eNoError)
    {
        aError(_("SNOPT 求解失败：%s"),Snopt::InfoMessage(infoValue));
        return result;
    }

    xopt.assign(x.begin(), x.end());
    return eNoError;
}

errc_t Snopt::init()
{
    initialized_ = false;
    api_ = nullptr;
    NLPInfo probinfo;
    errc_t rc = problem_.getInfo(probinfo);
    if (rc != eNoError)
    {
        aError(_("获取非线性规划问题维度信息失败"));
        return rc;
    }

    SnoptAPI* api = aSnopt_Find();
    if (!api)
    {
        aError(_("无法加载 SNOPT 动态库"));
        return eErrorNotFound;
    }
    api_ = api;

    // 允许重复初始化，先释放旧的工作区
    delete[] cw_;
    delete[] iw_;
    delete[] rw_;
    cw_ = nullptr;
    iw_ = nullptr;
    rw_ = nullptr;

    lencw_ = kMinWorkspaceSize;
    leniw_ = kMinWorkspaceSize;
    lenrw_ = kMinWorkspaceSize;
    cw_ = new char[8 * lencw_];
    iw_ = new long int[leniw_];
    rw_ = new double[lenrw_];

    // 初始化 SNOPT：Print 文件静默，Summary 输出到标准输出
    long int iprint = 0;                                                // Print 文件单元号；<=0 时不输出 Print 文件（典型值 9）
    long int isumm = 6;                                                 // Summary 文件单元号；6 为标准输出，<=0 时不输出 Summary 文件
    long int cwlen = 8 * lencw_;                                        // cw_ 的字符总长度，作为 Fortran 字符串长度参数传入
    api->sninit_(&iprint, &isumm, cw_, &lencw_, iw_, &leniw_, rw_, &lenrw_, cwlen);

    // 根据问题规模估算所需的最小工作区。
    // nF、n、nxname、nFname、neA、neG 的定义与 snOptA 的对应参数相同
    long int n  = static_cast<long int>(probinfo.getNumVariable());     // 变量个数 n（矩阵 A、G 的列数，n > 0）
    long int nf = static_cast<long int>(probinfo.getNumObjConstr());    // 问题函数 F 的维数，包含目标函数和全部约束（nf > 0）
    long int nxname = 1;                                                // 变量名数量；1 表示不提供变量名（使用通用名），否则应为 n
    long int nfname = 1;                                                // 问题函数名数量；1 表示不提供函数名（使用通用名），否则应为 nf
    long int neA = -1;                                                  // 线性部分 A 的非零元个数；-1 表示尚未确定（仅用于内存估算）
    long int neG = -1;                                                  // 非线性部分 G 的非零元个数；-1 表示尚未确定（仅用于内存估算）
    long int info = 0;                                                  // snmema_ 返回状态：104 成功并给出估计；81 工作区长度不足 500
    long int mincw = lencw_;                                            // 估计所需的最小字符工作区长度（单位：8 字符块）
    long int miniw = leniw_;                                            // 估计所需的最小整数工作区长度（元素个数）
    long int minrw = lenrw_;                                            // 估计所需的最小实数工作区长度（元素个数）
    api->snmema_(&info, &nf, &n, &nxname, &nfname, &neA, &neG,
                 &mincw, &miniw, &minrw,
                 cw_, &lencw_, iw_, &leniw_, rw_, &lenrw_, cwlen);

    reserve(mincw, miniw, minrw);

    initialized_ = true;
    return eNoError;
}


AST_NAMESPACE_END

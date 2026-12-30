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

} // namespace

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

    if (mincw > lencw_ || miniw > leniw_ || minrw > lenrw_)
    {
        // 扩容并保留 sninit_ 已经写入的选项
        long int oldLencw = lencw_;                                     // 扩容前的字符工作区长度（用于确定需拷贝的数据量）
        long int oldLeniw = leniw_;                                     // 扩容前的整数工作区长度
        long int oldLenrw = lenrw_;                                     // 扩容前的实数工作区长度
        lencw_ = std::max(lencw_, mincw);
        leniw_ = std::max(leniw_, miniw);
        lenrw_ = std::max(lenrw_, minrw);

        char* newCw = new char[8 * lencw_];
        long int* newIw = new long int[leniw_];
        double* newRw = new double[lenrw_];
        std::memcpy(newCw, cw_, static_cast<size_t>(8 * std::min(lencw_, oldLencw)) * sizeof(char));
        std::memcpy(newIw, iw_, static_cast<size_t>(std::min(leniw_, oldLeniw)) * sizeof(long int));
        std::memcpy(newRw, rw_, static_cast<size_t>(std::min(lenrw_, oldLenrw)) * sizeof(double));

        delete[] cw_;
        delete[] iw_;
        delete[] rw_;
        cw_ = newCw;
        iw_ = newIw;
        rw_ = newRw;
        cwlen = 8 * lencw_;

        // 通过选项接口通知 SNOPT 新的工作区长度
        this->setOptionInt("Total real workspace   ", lenrw_);
        this->setOptionInt("Total integer workspace", leniw_);
    }

    initialized_ = true;
    return eNoError;
}


AST_NAMESPACE_END

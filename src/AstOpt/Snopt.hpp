///
/// @file      Snopt.hpp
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

#pragma once

#include "AstGlobal.h"
#include "AstUtil/StringView.hpp"
#include <vector>

AST_NAMESPACE_BEGIN

/*!
    @addtogroup 
    @{
*/

class NLPProblem;
class SnoptAPI;

/// @brief SNOPT 求解器接口
class AST_OPT_API Snopt
{
public:
    Snopt(NLPProblem& problem);
    ~Snopt();
    using integer = long int;
    using doublereal = double;
public:
    /// @brief 获取 SNOPT 退出码对应的说明
    static const char* InfoMessage(long int info);
    
    errc_t solve(std::vector<double>& xopt);
    errc_t setOptionInt (StringView option, int value);
    errc_t setOptionReal(StringView option, double value);
    errc_t getOptionInt(StringView option, int& value);
    errc_t getOptionReal(StringView option, double& value);
private:
    errc_t init();

    /// @brief 申请工作区容量，如果申请容量大于当前容量则重新分配内存，否则不进行任何操作
    /// @param lencw 字符工作区长度（单位：8 字符块，须满足 lencw >= 500）
    /// @param leniw 整数工作区长度（元素个数，须满足 leniw >= 500）
    /// @param lenrw 实数工作区长度（元素个数，须满足 lenrw >= 500）
    void reserve(integer lencw, integer leniw, integer lenrw);
private:
    NLPProblem& problem_;               /// 非线性规划问题
    bool        initialized_{false};    /// 工作区是否已初始化成功
    SnoptAPI*   api_{};                 /// SNOPT 动态库接口（非拥有指针）
    char*       cw_{};                  /// 字符工作区，共 8*lencw_ 个字符（SNOPT 按 8 字符一块使用）
    long int*   iw_{};                  /// 整数工作区，共 leniw_ 个元素
    double*     rw_{};                  /// 实数工作区，共 lenrw_ 个元素
    long int    lencw_{};               /// 字符工作区长度（单位：8 字符块，须满足 lencw_ >= 500）
    long int    leniw_{};               /// 整数工作区长度（元素个数，须满足 leniw_ >= 500）
    long int    lenrw_{};               /// 实数工作区长度（元素个数，须满足 lenrw_ >= 500）
};


/*! @} */

AST_NAMESPACE_END

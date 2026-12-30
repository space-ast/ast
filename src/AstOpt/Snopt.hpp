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

AST_NAMESPACE_BEGIN

/*!
    @addtogroup 
    @{
*/

class NLPProblem;
class SnoptAPI;

class Snopt
{
public:
    Snopt(NLPProblem& problem);
    ~Snopt();
public:
    errc_t setOptionInt (StringView option, int value);
    errc_t setOptionReal(StringView option, double value);
    errc_t getOptionInt(StringView option, int& value);
    errc_t getOptionReal(StringView option, double& value);
protected:
    errc_t init();
private:
    NLPProblem& problem_;               /// 非线性规划问题
    bool        initialized_{false};    /// 工作区是否已初始化成功
    SnoptAPI*   api_{};                 /// SNOPT 动态库接口（非拥有指针，由 SnoptAPI 单例管理）
    char*       cw_{};                  /// 字符工作区，共 8*lencw_ 个字符（SNOPT 按 8 字符一块使用）
    long int*   iw_{};                  /// 整数工作区，共 leniw_ 个元素
    double*     rw_{};                  /// 实数工作区，共 lenrw_ 个元素
    long int    lencw_{};               /// 字符工作区长度（单位：8 字符块，须满足 lencw_ >= 500）
    long int    leniw_{};               /// 整数工作区长度（元素个数，须满足 leniw_ >= 500）
    long int    lenrw_{};               /// 实数工作区长度（元素个数，须满足 lenrw_ >= 500）
};


/*! @} */

AST_NAMESPACE_END

///
/// @file      NLPSolver.hpp
/// @brief     
/// @details   ~
/// @author    axel
/// @date      16.11.2025
/// @copyright 版权所有 (C) 2025-present, ast项目.
///
/// ast项目（https://github.com/space-ast/ast）
/// 本项目基于 Apache 2.0 开源许可证分发。
/// 您可在遵守许可证条款的前提下使用、修改和分发本软件。
/// 许可证全文请见：
/// 
///    http://www.apache.org/licenses/LICENSE-2.0
/// 
/// 重要须知：
/// 软件按“现有状态”提供，无任何明示或暗示的担保条件。
/// 除非法律要求或书面同意，作者与贡献者不承担任何责任。
/// 使用本软件所产生的风险，需由您自行承担。
 
#pragma once
 
#include "AstGlobal.h"
#include "NLPProblem.hpp"
#include "AstUtil/StringView.hpp"

AST_NAMESPACE_BEGIN
 

/// @brief 非线性规划求解器基类
class AST_OPT_API NLPSolver
{
public:
    virtual ~NLPSolver() {}
    /// @brief 获取求解器名称
    virtual std::string name() const;

    /// @brief 求解非线性规划问题
    virtual errc_t solve(NLPProblem& prob, std::vector<double>& xopt) = 0;

    /// @brief 设置是否输出详细信息
    virtual errc_t setVerbose(bool verbose) {return eErrorUnsupported; };

    /// @brief 设置整数选项
    /// @param option 选项名称
    /// @param value 选项值
    virtual errc_t setOptionInt(StringView option, int value) {return eErrorUnsupported; };

    /// @brief 获取整数选项
    /// @param option 选项名称
    /// @param value 选项值
    virtual errc_t getOptionInt(StringView option, int& value) {return eErrorUnsupported; };

    /// @brief 设置实数选项
    /// @param option 选项名称
    /// @param value 选项值
    virtual errc_t setOptionReal(StringView option, double value) {return eErrorUnsupported; };
    
    /// @brief 获取实数选项
    /// @param option 选项名称
    /// @param value 选项值
    virtual errc_t getOptionReal(StringView option, double& value) {return eErrorUnsupported; };
};

 
AST_NAMESPACE_END
 





///
/// @file      NLETypes.hpp
/// @brief
/// @details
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

#pragma once

#include "AstGlobal.h"
#include "AstMath/VectorView.hpp"
#include <vector>
#include <string>

AST_NAMESPACE_BEGIN

/*!
    @addtogroup 
    @{
*/


using NLPVector = VectorView<double>;
using NLPConstVector = VectorView<const double>;


/// @brief 非线性规划问题的维度信息
class NLPInfo
{

public:
    int getNumConstraint() const
    {
        return getNumConstraintEq() + getNumConstraintIneq();
    }
    int getNumObjConstr() const
    {
        return getNumObjective() + getNumConstraint();
    }
    int getNumVariable() const
    {
        return numVariable_;
    }
    int getNumObjective() const
    {
        return numObjective_;
    }
    int getNumConstraintEq() const
    {
        return numConstraintEq_;
    }
    int getNumConstraintIneq() const
    {
        return numConstraintIneq_;
    }

    std::string& name(){return name_;}
    int& numVariable(){return numVariable_;}
    int& numConstraintEq(){return numConstraintEq_;}
    int& numConstraintIneq(){return numConstraintIneq_;}
    int& numObjective(){return numObjective_;}
public:
    std::string name_{};              ///< 问题名称
    int  numVariable_{ 0 };           ///< 优化变量的维度，默认为0
    int  numObjective_{ 0 };          ///< 优化目标的维度，默认为0
    int  numConstraintEq_{ 0 };       ///< 等式约束的维度，默认为0
    int  numConstraintIneq_{ 0 };     ///< 不等式约束维度，默认为0
};


// @brief 非线性规划问题的雅可比矩阵信息，即雅可比矩阵的稀疏模式
class NLPJacInfo
{
public:
    std::vector<int> idxVariable_{};       ///< 变量索引，从0开始
    std::vector<int> idxConstraint_{};     ///< 约束索引，从0开始
};

/// @brief 非线性规划问题的向量上下界
class NLPVectorBounds
{
public:
    size_t size() const { return lower_.size(); }
    NLPVector& lower(){return lower_;}
    NLPVector& upper(){return upper_;}
    const NLPVector& vector() const {return lower_;}
    const NLPVector& upper() const {return upper_;}
public:
    NLPVector lower_{};
    NLPVector upper_{};
};

/// @brief 非线性规划问题的上下界值
class NLPBounds
{
public:
    NLPVectorBounds& variable(){return variable_;}
    NLPVectorBounds& constraint(){return constraint_;}
public:
    NLPVectorBounds variable_{};        ///< 优化变量的上下界，不设置则默认是  -∞ <= variable <= +∞
    NLPVectorBounds constraint_{};      ///< 约束上下界，默认等式约束在前，不等式约束在后，等式约束默认期望值为 0，不等式约束默认上下界为 -∞ <= ineq <= 0
};

/// @brief 非线性规划问题输入
class NLPInput
{
public:
    NLPVector& variable(){return variable_;}
    const NLPVector& variable() const {return variable_;}
public:
    NLPVector variable_{};
};

/// @brief 非线性规划问题输出
class NLPOutput
{
public:
    NLPVector& objective(){return objective_;}
    NLPVector& constraint(){return constraint_;}
public:
    NLPVector objective_{};
    NLPVector constraint_{};
};


/*! @} */

AST_NAMESPACE_END

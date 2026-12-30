///
/// @file      INLPProblem.hpp
/// @brief     非线性规划问题描述接口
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
#include "NLPTypes.hpp"
#include <vector>


AST_NAMESPACE_BEGIN


class INLPProblem
{
public:
    /// @brief 虚析构函数
    virtual ~INLPProblem() = default;

    /// @brief 获取问题的维度信息等
    virtual errc_t getInfo(NLPInfo& info) const = 0;

    /// @brief 计算目标函数和约束
    /// @param variables 优化变量
    /// @param objective 目标函数值，如果不需要输出目标函数值，则为 nullptr
    /// @param constraints 约束值，默认等式约束在前，不等式约束在后，等式约束默认期望值为 0，不等式约束默认上下界为 -∞ <= ineq <= 0，如果不需要输出约束值则为空
    /// @return 
    virtual errc_t evalFitness(const NLPVector& variables, double* objective, NLPVector& constraints) const = 0;

    /// @brief 获取问题的设计变量与约束的上下界
    virtual errc_t getBounds(NLPBounds& /*bounds*/) const {return eErrorNotImplemented;};

    /// @brief 是否实现了获取变量与约束上下界接口
    virtual bool hasBounds() const { return false;}

    /// @brief 计算目标函数梯度
    /// @param variables 优化变量
    /// @param grad 目标函数梯度
    /// @return 
    virtual errc_t evalGradient(const NLPVector& /*variables*/, NLPVector& /*grad*/) const {return eErrorNotImplemented;};

    /// @brief 是否实现了目标函数梯度计算接口
    virtual bool hasGradient() const { return false;}

    /// @brief 获取问题的雅可比矩阵的稀疏模式
    virtual errc_t getJacobiSparsity(NLPJacInfo& /*info*/) const {return eErrorNotImplemented;};

    /// @brief 是否实现了雅可比矩阵稀疏模式获取接口
    virtual bool hasJacobiSparsity() const { return false;}

    /// @brief 计算非线性方程的Jacobi矩阵
    /// @param variables 优化变量
    /// @param numConstraint 约束维度
    /// @param nzElemjacobi  jacobi矩阵非零元素
    virtual errc_t evalJacobi(const NLPVector& /*variables*/, int /*numConstraint*/, int /*nnzJacobi*/, double* /*nzElemjacobi*/) const {return eErrorNotImplemented;};

    /// @brief 是否实现了雅可比矩阵计算接口
    virtual bool hasJacobi() const { return false;}

    /// @brief 获取初始猜测值(迭代初值/迭代起始点)
    virtual errc_t getInitialGuess(NLPVector& /*variables*/) const {return eErrorNotImplemented;};

    /// @brief 是否实现了初始猜测值获取接口
    virtual bool hasInitialGuess() const { return false;}

};

 
AST_NAMESPACE_END
 

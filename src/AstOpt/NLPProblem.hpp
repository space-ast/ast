///
/// @file      NLPProblem.hpp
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
#include "NLPTypes.hpp"
#include "INLPProblem.hpp"

AST_NAMESPACE_BEGIN

/*!
    @addtogroup 
    @{
*/

class INLPProblem;

class AST_OPT_API NLPProblem
{
public:
    explicit NLPProblem(INLPProblem* inner);
    ~NLPProblem();
    errc_t getInfo(NLPInfo& info) const;
    errc_t evalFitness(NLPConstVector& variables, double* objective, NLPVector& constraints) const;
    errc_t evalObjective(int numVariables, const double* variables, double* objective) const;
    errc_t getBounds(NLPBounds& bounds) const;
    bool hasBounds() const;
    errc_t evalGradient(NLPConstVector& variables, NLPVector& grad) const;
    bool hasGradient() const;
    errc_t getJacobiSparsity(NLPJacInfo& info) const;
    bool hasJacobiSparsity() const;
    errc_t evalJacobi(NLPConstVector& variables, int numConstraint, int nnzJacobi, double* nzElemjacobi) const;
    bool hasJacobi() const;
    errc_t getInitialGuess(NLPVector& variables) const;
    bool hasInitialGuess() const;
    INLPProblem* inner() const {return inner_;}
private:
    A_DISABLE_COPY(NLPProblem);
    NLPInfo info_{};        ///< 非线性规划问题信息
    INLPProblem* inner_{};  ///< 非线性规划问题接口
};


/*! @} */

AST_NAMESPACE_END

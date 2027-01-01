/// @file      OptTestProblem.hpp
/// @brief     优化求解器单元测试共用的可配置 NLP 问题
/// @details   默认是示例中的二维单等式约束问题，可通过开关和回调注入边界、导数和错误路径。
#pragma once

#include "AstOpt/INLPProblem.hpp"

#include <functional>
#include <string>
#include <vector>

AST_NAMESPACE_BEGIN

class OptTestProblem : public INLPProblem
{
public:
    int numVariable{2};
    int numObjective{1};
    int numConstraintEq{1};
    int numConstraintIneq{0};
    std::string problemName{};
    errc_t infoError{eNoError};

    bool boundsEnabled{false};
    errc_t boundsError{eNoError};
    std::function<errc_t(NLPBounds&)> boundsCallback;

    bool gradientEnabled{false};
    errc_t gradientError{eNoError};
    std::function<errc_t(NLPConstVector&, NLPVector&)> gradientCallback;

    bool jacobiEnabled{false};
    bool jacobiSparsityEnabled{false};
    errc_t jacobiError{eNoError};
    errc_t jacobiSparsityError{eNoError};
    std::vector<int> sparsityConstraint{0, 0};
    std::vector<int> sparsityVariable{0, 1};
    std::function<errc_t(NLPConstVector&, int, int, double*)> jacobiCallback;

    bool initialGuessEnabled{false};
    errc_t initialGuessError{eNoError};
    std::function<errc_t(NLPVector&)> initialGuessCallback;

    std::function<errc_t(NLPConstVector&, double*, NLPVector&)> fitnessCallback;

    errc_t getInfo(NLPInfo& info) const override
    {
        if (infoError != eNoError)
            return infoError;
        info.numVariable() = numVariable;
        info.numObjective() = numObjective;
        info.numConstraintEq() = numConstraintEq;
        info.numConstraintIneq() = numConstraintIneq;
        info.name() = problemName;
        return eNoError;
    }

    errc_t evalFitness(NLPConstVector& variables, double* objective, NLPVector& constraints) const override
    {
        if (fitnessCallback)
            return fitnessCallback(variables, objective, constraints);
        if (variables.size() < 2)
            return eErrorInvalidParam;
        if (objective)
            *objective = -(variables[1] - 2.0) * (variables[1] - 2.0);
        if (!constraints.empty())
            constraints[0] = -(variables[0] * variables[0] + variables[1] - 1.0);
        return eNoError;
    }

    errc_t getBounds(NLPBounds& bounds) const override
    {
        if (boundsError != eNoError)
            return boundsError;
        if (boundsCallback)
            return boundsCallback(bounds);

        if (bounds.variable().lower().size() >= 1)
        {
            bounds.variable().lower()[0] = -1.0;
            bounds.variable().upper()[0] = 1.0;
        }
        if (bounds.variable().lower().size() >= 2)
        {
            bounds.variable().lower()[1] = -1.0e19;
            bounds.variable().upper()[1] = 1.0e19;
        }
        for (int i = 0; i < numConstraintEq; ++i)
        {
            const size_t index = static_cast<size_t>(i);
            if (index >= bounds.constraint().lower().size())
                break;
            bounds.constraint().lower()[index] = 0.0;
            bounds.constraint().upper()[index] = 0.0;
        }
        for (int i = 0; i < numConstraintIneq; ++i)
        {
            const size_t index = static_cast<size_t>(numConstraintEq + i);
            if (index < bounds.constraint().lower().size())
            {
                bounds.constraint().lower()[index] = -1.0e19;
                bounds.constraint().upper()[index] = 0.0;
            }
        }
        return eNoError;
    }

    bool hasBounds() const override { return boundsEnabled; }

    errc_t evalGradient(NLPConstVector& variables, NLPVector& grad) const override
    {
        if (gradientError != eNoError)
            return gradientError;
        if (gradientCallback)
            return gradientCallback(variables, grad);
        if (variables.size() < 2 || grad.size() < 2)
            return eErrorInvalidParam;
        grad[0] = 0.0;
        grad[1] = -2.0 * (variables[1] - 2.0);
        return eNoError;
    }

    bool hasGradient() const override { return gradientEnabled; }

    errc_t getJacobiSparsity(NLPJacInfo& info) const override
    {
        if (jacobiSparsityError != eNoError)
            return jacobiSparsityError;
        info.idxConstraint_ = sparsityConstraint;
        info.idxVariable_ = sparsityVariable;
        return eNoError;
    }

    bool hasJacobiSparsity() const override { return jacobiSparsityEnabled; }

    errc_t evalJacobi(NLPConstVector& variables, int numConstraint, int nnzJacobi,
                      double* nzElemjacobi) const override
    {
        if (jacobiError != eNoError)
            return jacobiError;
        if (jacobiCallback)
            return jacobiCallback(variables, numConstraint, nnzJacobi, nzElemjacobi);
        if (variables.size() < 2 || nnzJacobi < 2)
            return eErrorInvalidParam;
        nzElemjacobi[0] = -2.0 * variables[0];
        nzElemjacobi[1] = -1.0;
        return eNoError;
    }

    bool hasJacobi() const override { return jacobiEnabled; }

    errc_t getInitialGuess(NLPVector& variables) const override
    {
        if (initialGuessError != eNoError)
            return initialGuessError;
        if (initialGuessCallback)
            return initialGuessCallback(variables);
        if (variables.size() < 2)
            return eErrorInvalidParam;
        variables[0] = 0.5;
        variables[1] = 1.5;
        return eNoError;
    }

    bool hasInitialGuess() const override { return initialGuessEnabled; }
};

AST_NAMESPACE_END

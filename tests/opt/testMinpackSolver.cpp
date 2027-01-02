/// @file      testMinpackSolver.cpp
/// @brief     MINPACK 求解器插件测试
/// @details   覆盖插件注册与选项接口、非线性方程组求解、n != m 与不支持问题的拒绝行为
/// @author    axel
/// @date      2027-01-01
/// @copyright 版权所有 (C) 2027-present, SpaceAST项目.

#include "ast/AstTestMacro.h"
#include "ast/NLPProblem.hpp"
#include "ast/NLPSolverProvider.hpp"

#include <cmath>
#include <functional>
#include <limits>
#include <memory>
#include <string>
#include <vector>

AST_USING_NAMESPACE

namespace {

/// @brief 用于测试的非线性方程组问题
class EquationProblem : public INLPProblem
{
public:
    int numVariable{0};
    int numObjective{0};
    int numConstraintEq{0};
    int numConstraintIneq{0};
    errc_t infoError{eNoError};
    errc_t initialGuessError{eNoError};
    std::function<errc_t(NLPConstVector&, double*, NLPVector&)> fitness;
    std::function<errc_t(NLPVector&)> initialGuess;
    bool boundsEnabled{false};

    errc_t getInfo(NLPInfo& info) const override
    {
        if (infoError != eNoError)
            return infoError;
        info.numVariable() = numVariable;
        info.numObjective() = numObjective;
        info.numConstraintEq() = numConstraintEq;
        info.numConstraintIneq() = numConstraintIneq;
        return eNoError;
    }

    errc_t evalFitness(NLPConstVector& variables, double* objective, NLPVector& constraints) const override
    {
        return fitness(variables, objective, constraints);
    }

    errc_t getInitialGuess(NLPVector& variables) const override
    {
        if (initialGuessError != eNoError)
            return initialGuessError;
        return initialGuess ? initialGuess(variables) : eErrorNotImplemented;
    }

    bool hasInitialGuess() const override { return static_cast<bool>(initialGuess); }
    bool hasBounds() const override { return boundsEnabled; }
    errc_t getBounds(NLPBounds&) const override { return eNoError; }
};

/// @brief 创建求解器；仅当当前构建配置未启用插件时跳过测试
#ifdef AST_TEST_MINPACK_PLUGIN_ENABLED
#define MINPACK_SOLVER_GUARD()                                                                 \
    std::unique_ptr<NLPSolver> solver(aNLPNewSolver("minpack"));                              \
    ASSERT_NE(solver.get(), nullptr) << "AstPluginMinpack 已启用，但创建 MINPACK 求解器失败";
#else
#define MINPACK_SOLVER_GUARD()                                                                 \
    std::unique_ptr<NLPSolver> solver;                                                         \
    GTEST_SKIP() << "当前构建配置未启用 AstPluginMinpack，跳过 MINPACK 插件测试";
#endif

} // namespace

TEST(MinpackSolver, FactoryAndOptions)
{
    MINPACK_SOLVER_GUARD();
    ASSERT_EQ(solver->name(), std::string("minpack"));

    double realValue = 0.0;

    EXPECT_EQ(solver->setOptionReal("tol", 1.0e-9), eNoError);
    EXPECT_EQ(solver->getOptionReal("tol", realValue), eNoError);
    EXPECT_DOUBLE_EQ(realValue, 1.0e-9);
    EXPECT_EQ(solver->setOptionReal("tol", 0.0), eErrorInvalidParam);
    EXPECT_EQ(solver->setOptionReal("tol", std::numeric_limits<double>::infinity()), eErrorInvalidParam);
    EXPECT_EQ(solver->setOptionReal("tol", std::numeric_limits<double>::quiet_NaN()), eErrorInvalidParam);
    EXPECT_EQ(solver->setOptionReal("unknown", 1.0), eErrorNotFound);
    EXPECT_EQ(solver->getOptionReal("unknown", realValue), eErrorNotFound);
}

TEST(MinpackSolver, SquareNonlinearSystem)
{
    MINPACK_SOLVER_GUARD();
    auto* problem = new EquationProblem();
    problem->numVariable = 2;
    problem->numConstraintEq = 2;
    problem->fitness = [](NLPConstVector& x, double* /*objective*/, NLPVector& constraints) -> errc_t {
        constraints[0] = x[0] * x[0] + x[1] * x[1] - 5.0;
        constraints[1] = x[0] - x[1] - 1.0;
        return eNoError;
    };
    problem->initialGuess = [](NLPVector& x) -> errc_t {
        x[0] = 1.0;
        x[1] = 0.0;
        return eNoError;
    };
    NLPProblem wrapped(problem);

    std::vector<double> xopt;
    EXPECT_EQ(solver->solve(wrapped, xopt), eNoError);
    ASSERT_EQ(xopt.size(), 2u);
    EXPECT_NEAR(xopt[0] * xopt[0] + xopt[1] * xopt[1], 5.0, 1.0e-6);
    EXPECT_NEAR(xopt[0] - xopt[1], 1.0, 1.0e-6);
}

TEST(MinpackSolver, DefaultInitialGuessIsZero)
{
    MINPACK_SOLVER_GUARD();
    auto* problem = new EquationProblem();
    problem->numVariable = 2;
    problem->numConstraintEq = 2;
    problem->fitness = [](NLPConstVector& x, double* /*objective*/, NLPVector& constraints) -> errc_t {
        constraints[0] = x[0] - 2.0;
        constraints[1] = x[1] + 3.0;
        return eNoError;
    };
    NLPProblem wrapped(problem);

    std::vector<double> xopt;
    EXPECT_EQ(solver->solve(wrapped, xopt), eNoError);
    ASSERT_EQ(xopt.size(), 2u);
    EXPECT_NEAR(xopt[0], 2.0, 1.0e-6);
    EXPECT_NEAR(xopt[1], -3.0, 1.0e-6);
}

TEST(MinpackSolver, RejectsNonSquareSystem)
{
    MINPACK_SOLVER_GUARD();
    std::vector<double> xopt{1.0, 2.0};

    {
        // 欠定：方程数 1 小于未知数 2
        auto* problem = new EquationProblem();
        problem->numVariable = 2;
        problem->numConstraintEq = 1;
        problem->fitness = [](NLPConstVector& x, double*, NLPVector& constraints) -> errc_t {
            constraints[0] = x[0] + x[1];
            return eNoError;
        };
        NLPProblem wrapped(problem);
        EXPECT_EQ(solver->solve(wrapped, xopt), eErrorUnsupported);
        EXPECT_TRUE(xopt.empty());
    }
    {
        // 超定：方程数 3 大于未知数 2
        auto* problem = new EquationProblem();
        problem->numVariable = 2;
        problem->numConstraintEq = 3;
        problem->fitness = [](NLPConstVector& x, double*, NLPVector& constraints) -> errc_t {
            constraints[0] = x[0] - 1.0;
            constraints[1] = x[1] - 2.0;
            constraints[2] = x[0] + x[1] - 3.0;
            return eNoError;
        };
        NLPProblem wrapped(problem);
        EXPECT_EQ(solver->solve(wrapped, xopt), eErrorUnsupported);
        EXPECT_TRUE(xopt.empty());
    }
}

TEST(MinpackSolver, RejectsUnsupportedProblems)
{
    MINPACK_SOLVER_GUARD();
    std::vector<double> xopt{1.0};

    {
        // 带目标函数的优化问题
        auto* problem = new EquationProblem();
        problem->numVariable = 1;
        problem->numObjective = 1;
        problem->fitness = [](NLPConstVector& x, double* objective, NLPVector&) -> errc_t {
            if (objective)
                *objective = x[0] * x[0];
            return eNoError;
        };
        NLPProblem wrapped(problem);
        EXPECT_EQ(solver->solve(wrapped, xopt), eErrorUnsupported);
        EXPECT_TRUE(xopt.empty());
    }
    {
        // 不等式约束
        auto* problem = new EquationProblem();
        problem->numVariable = 1;
        problem->numConstraintEq = 1;
        problem->numConstraintIneq = 1;
        problem->fitness = [](NLPConstVector& x, double*, NLPVector& constraints) -> errc_t {
            constraints[0] = x[0] - 1.0;
            constraints[1] = 1.0 - x[0];
            return eNoError;
        };
        NLPProblem wrapped(problem);
        EXPECT_EQ(solver->solve(wrapped, xopt), eErrorUnsupported);
        EXPECT_TRUE(xopt.empty());
    }
    {
        // 带边界的问题
        auto* problem = new EquationProblem();
        problem->numVariable = 1;
        problem->numConstraintEq = 1;
        problem->boundsEnabled = true;
        problem->fitness = [](NLPConstVector& x, double*, NLPVector& constraints) -> errc_t {
            constraints[0] = x[0] - 1.0;
            return eNoError;
        };
        NLPProblem wrapped(problem);
        EXPECT_EQ(solver->solve(wrapped, xopt), eErrorUnsupported);
        EXPECT_TRUE(xopt.empty());
    }
}

TEST(MinpackSolver, RejectsOversizedWorkspace)
{
    MINPACK_SOLVER_GUARD();
    auto* problem = new EquationProblem();
    problem->numVariable = std::numeric_limits<int>::max();
    problem->numConstraintEq = problem->numVariable;
    problem->fitness = [](NLPConstVector&, double*, NLPVector&) -> errc_t {
        return eNoError;
    };
    NLPProblem wrapped(problem);

    std::vector<double> xopt;
    EXPECT_EQ(solver->solve(wrapped, xopt), eErrorInvalidParam);
    EXPECT_TRUE(xopt.empty());
}

TEST(MinpackSolver, RejectsInvalidProblemData)
{
    MINPACK_SOLVER_GUARD();
    std::vector<double> xopt;

    {
        auto* problem = new EquationProblem();
        problem->numVariable = 0;
        problem->numConstraintEq = 0;
        problem->fitness = [](NLPConstVector&, double*, NLPVector&) -> errc_t { return eNoError; };
        NLPProblem wrapped(problem);
        EXPECT_EQ(solver->solve(wrapped, xopt), eErrorInvalidParam);
        EXPECT_TRUE(xopt.empty());
    }
    {
        auto* problem = new EquationProblem();
        problem->infoError = eErrorInvalidParam;
        problem->numVariable = 1;
        problem->numConstraintEq = 1;
        problem->fitness = [](NLPConstVector&, double*, NLPVector&) -> errc_t { return eNoError; };
        NLPProblem wrapped(problem);
        EXPECT_EQ(solver->solve(wrapped, xopt), eErrorInvalidParam);
        EXPECT_TRUE(xopt.empty());
    }
    {
        auto* problem = new EquationProblem();
        problem->numVariable = 1;
        problem->numConstraintEq = 1;
        problem->fitness = [](NLPConstVector& x, double*, NLPVector& constraints) -> errc_t {
            constraints[0] = x[0] - 1.0;
            return eNoError;
        };
        problem->initialGuess = [](NLPVector&) -> errc_t { return eErrorInvalidParam; };
        NLPProblem wrapped(problem);
        EXPECT_EQ(solver->solve(wrapped, xopt), eErrorInvalidParam);
        EXPECT_TRUE(xopt.empty());
    }
    {
        auto* problem = new EquationProblem();
        problem->numVariable = 1;
        problem->numConstraintEq = 1;
        problem->fitness = [](NLPConstVector& x, double*, NLPVector& constraints) -> errc_t {
            constraints[0] = x[0] - 1.0;
            return eNoError;
        };
        problem->initialGuess = [](NLPVector& x) -> errc_t {
            x[0] = std::numeric_limits<double>::quiet_NaN();
            return eNoError;
        };
        NLPProblem wrapped(problem);
        EXPECT_EQ(solver->solve(wrapped, xopt), eErrorInvalidParam);
        EXPECT_TRUE(xopt.empty());
    }
    {
        auto* problem = new EquationProblem();
        problem->numVariable = 1;
        problem->numConstraintEq = 1;
        problem->fitness = [](NLPConstVector&, double*, NLPVector&) -> errc_t {
            return eErrorInvalidParam;
        };
        NLPProblem wrapped(problem);
        EXPECT_EQ(solver->solve(wrapped, xopt), eError);
        EXPECT_TRUE(xopt.empty());
    }
}

GTEST_MAIN()

#include "ast/AstTestMacro.h"
#include "ast/NLPProblem.hpp"
#include "ast/NLPSolverProvider.hpp"
#include "OptTestProblem.hpp"

#include <memory>
#include <string>
#include <vector>

AST_USING_NAMESPACE

namespace {

#ifdef AST_TEST_NLOPT_PLUGIN_ENABLED
#define NLOPT_SOLVER_GUARD()                                                                    \
    std::unique_ptr<NLPSolver> solver(aNLPNewSolver("nlopt"));                                 \
    ASSERT_NE(solver.get(), nullptr) << "AstPluginNLopt 已启用，但创建 NLOPT 求解器失败";
#else
#define NLOPT_SOLVER_GUARD()                                                                    \
    std::unique_ptr<NLPSolver> solver;                                                         \
    GTEST_SKIP() << "当前构建配置未启用 AstPluginNLopt，跳过 NLOPT 插件测试";
#endif

} // namespace

TEST(NLoptSolver, DerivativeFreeAndInitialGuessFallback)
{
    NLOPT_SOLVER_GUARD();
    EXPECT_EQ(solver->name(), std::string("NLopt"));

    {
        auto* raw = new OptTestProblem();
        raw->numConstraintEq = 0;
        raw->numConstraintIneq = 0;
        raw->boundsEnabled = true;
        raw->boundsCallback = [](NLPBounds& bounds) -> errc_t {
            bounds.variable().lower()[0] = -1.0;
            bounds.variable().upper()[0] = 1.0;
            bounds.variable().lower()[1] = -1.0;
            bounds.variable().upper()[1] = 1.0;
            return eNoError;
        };
        raw->initialGuessEnabled = true;
        raw->initialGuessCallback = [](NLPVector& x) -> errc_t {
            x[0] = -2.0;
            x[1] = 2.0;
            return eNoError;
        };
        raw->fitnessCallback = [](NLPConstVector& x, double* objective, NLPVector&) -> errc_t {
            if (objective)
                *objective = (x[0] - 0.2) * (x[0] - 0.2) + (x[1] + 0.3) * (x[1] + 0.3);
            return eNoError;
        };
        NLPProblem problem(raw);
        std::vector<double> xopt;
        EXPECT_EQ(solver->solve(problem, xopt), eNoError);
        ASSERT_EQ(xopt.size(), 2u);
        EXPECT_NEAR(xopt[0], 0.2, 1e-3);
        EXPECT_NEAR(xopt[1], -0.3, 1e-3);
    }

    {
        auto* raw = new OptTestProblem();
        raw->numConstraintEq = 0;
        raw->numConstraintIneq = 0;
        raw->boundsEnabled = true;
        raw->boundsCallback = [](NLPBounds& bounds) -> errc_t {
            bounds.variable().lower()[0] = -1.0;
            bounds.variable().upper()[0] = 1.0;
            bounds.variable().lower()[1] = -1.0;
            bounds.variable().upper()[1] = 1.0;
            return eNoError;
        };
        raw->initialGuessEnabled = true;
        raw->initialGuessError = eErrorInvalidParam;
        raw->gradientEnabled = true;
        raw->gradientCallback = [](NLPConstVector& x, NLPVector& grad) -> errc_t {
            grad[0] = 2.0 * (x[0] - 0.2);
            grad[1] = 2.0 * (x[1] + 0.3);
            return eNoError;
        };
        raw->fitnessCallback = [](NLPConstVector& x, double* objective, NLPVector&) -> errc_t {
            if (objective)
                *objective = (x[0] - 0.2) * (x[0] - 0.2) + (x[1] + 0.3) * (x[1] + 0.3);
            return eNoError;
        };
        NLPProblem problem(raw);
        std::vector<double> xopt;
        EXPECT_EQ(solver->solve(problem, xopt), eNoError);
        ASSERT_EQ(xopt.size(), 2u);
        EXPECT_NEAR(xopt[0], 0.2, 1e-5);
        EXPECT_NEAR(xopt[1], -0.3, 1e-5);
    }
}

TEST(NLoptSolver, ConstraintMappingForSLSQPAndCOBYLA)
{
    NLOPT_SOLVER_GUARD();

    {
        auto* raw = new OptTestProblem();
        raw->numVariable = 1;
        raw->numConstraintEq = 0;
        raw->numConstraintIneq = 1;
        raw->boundsEnabled = true;
        raw->boundsCallback = [](NLPBounds& bounds) -> errc_t {
            bounds.variable().lower()[0] = -2.0;
            bounds.variable().upper()[0] = 2.0;
            bounds.constraint().lower()[0] = -1.0;
            bounds.constraint().upper()[0] = 1.0;
            return eNoError;
        };
        raw->gradientEnabled = true;
        raw->gradientCallback = [](NLPConstVector& x, NLPVector& grad) -> errc_t {
            grad[0] = 2.0 * (x[0] - 0.3);
            return eNoError;
        };
        raw->jacobiEnabled = true;
        raw->jacobiSparsityEnabled = true;
        raw->sparsityConstraint = {0};
        raw->sparsityVariable = {0};
        raw->jacobiCallback = [](NLPConstVector&, int, int nnz, double* values) -> errc_t {
            for (int i = 0; i < nnz; ++i)
                values[i] = 1.0;
            return eNoError;
        };
        raw->initialGuessEnabled = true;
        raw->initialGuessCallback = [](NLPVector& x) -> errc_t {
            x[0] = 0.0;
            return eNoError;
        };
        raw->fitnessCallback = [](NLPConstVector& x, double* objective, NLPVector& constraints) -> errc_t {
            if (objective)
                *objective = (x[0] - 0.3) * (x[0] - 0.3);
            if (!constraints.empty())
                constraints[0] = x[0];
            return eNoError;
        };
        NLPProblem problem(raw);
        std::vector<double> xopt;
        EXPECT_EQ(solver->solve(problem, xopt), eNoError);
        ASSERT_EQ(xopt.size(), 1u);
        EXPECT_NEAR(xopt[0], 0.3, 1e-4);
    }

    {
        auto* raw = new OptTestProblem();
        raw->numVariable = 1;
        raw->numConstraintEq = 1;
        raw->numConstraintIneq = 0;
        raw->gradientEnabled = true;
        raw->gradientCallback = [](NLPConstVector& x, NLPVector& grad) -> errc_t {
            grad[0] = 2.0 * (x[0] - 0.3);
            return eNoError;
        };
        raw->jacobiEnabled = true;
        raw->jacobiSparsityEnabled = false;
        raw->jacobiCallback = [](NLPConstVector&, int, int nnz, double* values) -> errc_t {
            for (int i = 0; i < nnz; ++i)
                values[i] = 1.0;
            return eNoError;
        };
        raw->initialGuessEnabled = true;
        raw->initialGuessCallback = [](NLPVector& x) -> errc_t {
            x[0] = 0.0;
            return eNoError;
        };
        raw->fitnessCallback = [](NLPConstVector& x, double* objective, NLPVector& constraints) -> errc_t {
            if (objective)
                *objective = (x[0] - 0.3) * (x[0] - 0.3);
            if (!constraints.empty())
                constraints[0] = x[0] - 0.3;
            return eNoError;
        };
        NLPProblem problem(raw);
        std::vector<double> xopt;
        EXPECT_EQ(solver->solve(problem, xopt), eNoError);
        ASSERT_EQ(xopt.size(), 1u);
        EXPECT_NEAR(xopt[0], 0.3, 1e-4);
    }

    {
        auto* raw = new OptTestProblem();
        raw->numVariable = 1;
        raw->numConstraintEq = 0;
        raw->numConstraintIneq = 1;
        raw->boundsEnabled = true;
        raw->boundsCallback = [](NLPBounds& bounds) -> errc_t {
            bounds.variable().lower()[0] = -1.0;
            bounds.variable().upper()[0] = 1.0;
            bounds.constraint().lower()[0] = -10.0;
            bounds.constraint().upper()[0] = 0.0;
            return eNoError;
        };
        raw->initialGuessEnabled = true;
        raw->initialGuessCallback = [](NLPVector& x) -> errc_t {
            x[0] = -0.5;
            return eNoError;
        };
        raw->fitnessCallback = [](NLPConstVector& x, double* objective, NLPVector& constraints) -> errc_t {
            if (objective)
                *objective = (x[0] - 0.3) * (x[0] - 0.3);
            if (!constraints.empty())
                constraints[0] = x[0];
            return eNoError;
        };
        NLPProblem problem(raw);
        std::vector<double> xopt;
        EXPECT_EQ(solver->solve(problem, xopt), eNoError);
        ASSERT_EQ(xopt.size(), 1u);
        EXPECT_NEAR(xopt[0], 0.0, 1e-2);
    }
}

TEST(NLoptSolver, RejectsInvalidDefinitions)
{
    NLOPT_SOLVER_GUARD();

    auto expectFailure = [&](OptTestProblem* raw, errc_t expected) {
        NLPProblem problem(raw);
        std::vector<double> xopt;
        EXPECT_EQ(solver->solve(problem, xopt), expected);
        EXPECT_TRUE(xopt.empty());
    };

    {
        auto* raw = new OptTestProblem();
        raw->infoError = eErrorInvalidParam;
        expectFailure(raw, eErrorInvalidParam);
    }
    {
        auto* raw = new OptTestProblem();
        raw->numObjective = 2;
        expectFailure(raw, eErrorUnsupported);
    }
    {
        auto* raw = new OptTestProblem();
        raw->numVariable = 0;
        expectFailure(raw, eErrorInvalidParam);
    }
    {
        auto* raw = new OptTestProblem();
        raw->numConstraintEq = -1;
        expectFailure(raw, eErrorInvalidParam);
    }
    {
        auto* raw = new OptTestProblem();
        raw->numVariable = 1;
        raw->numConstraintEq = 0;
        raw->numConstraintIneq = 0;
        raw->boundsEnabled = true;
        raw->boundsError = eErrorInvalidParam;
        raw->fitnessCallback = [](NLPConstVector&, double*, NLPVector&) -> errc_t { return eNoError; };
        expectFailure(raw, eErrorInvalidParam);
    }
    {
        auto* raw = new OptTestProblem();
        raw->numVariable = 1;
        raw->gradientEnabled = true;
        raw->jacobiEnabled = true;
        raw->jacobiSparsityEnabled = true;
        raw->jacobiSparsityError = eErrorInvalidParam;
        raw->fitnessCallback = [](NLPConstVector& x, double* objective, NLPVector& constraints) -> errc_t {
            if (objective)
                *objective = x[0] * x[0];
            if (!constraints.empty())
                constraints[0] = x[0];
            return eNoError;
        };
        raw->gradientCallback = [](NLPConstVector& x, NLPVector& grad) -> errc_t {
            grad[0] = 2.0 * x[0];
            return eNoError;
        };
        raw->jacobiCallback = [](NLPConstVector&, int, int nnz, double* values) -> errc_t {
            for (int i = 0; i < nnz; ++i)
                values[i] = 1.0;
            return eNoError;
        };
        raw->sparsityConstraint = {0};
        raw->sparsityVariable = {0};
        expectFailure(raw, eErrorInvalidParam);
    }
    {
        auto* raw = new OptTestProblem();
        raw->numVariable = 1;
        raw->gradientEnabled = true;
        raw->jacobiEnabled = true;
        raw->jacobiSparsityEnabled = true;
        raw->sparsityConstraint = {0};
        raw->sparsityVariable = {0, 1};
        raw->fitnessCallback = [](NLPConstVector& x, double* objective, NLPVector& constraints) -> errc_t {
            if (objective)
                *objective = x[0] * x[0];
            if (!constraints.empty())
                constraints[0] = x[0];
            return eNoError;
        };
        raw->gradientCallback = [](NLPConstVector& x, NLPVector& grad) -> errc_t {
            grad[0] = 2.0 * x[0];
            return eNoError;
        };
        raw->jacobiCallback = [](NLPConstVector&, int, int nnz, double* values) -> errc_t {
            for (int i = 0; i < nnz; ++i)
                values[i] = 1.0;
            return eNoError;
        };
        expectFailure(raw, eErrorInvalidParam);
    }
    {
        auto* raw = new OptTestProblem();
        raw->numVariable = 1;
        raw->gradientEnabled = true;
        raw->jacobiEnabled = true;
        raw->jacobiSparsityEnabled = true;
        raw->sparsityConstraint = {2};
        raw->sparsityVariable = {0};
        raw->fitnessCallback = [](NLPConstVector& x, double* objective, NLPVector& constraints) -> errc_t {
            if (objective)
                *objective = x[0] * x[0];
            if (!constraints.empty())
                constraints[0] = x[0];
            return eNoError;
        };
        raw->gradientCallback = [](NLPConstVector& x, NLPVector& grad) -> errc_t {
            grad[0] = 2.0 * x[0];
            return eNoError;
        };
        raw->jacobiCallback = [](NLPConstVector&, int, int nnz, double* values) -> errc_t {
            for (int i = 0; i < nnz; ++i)
                values[i] = 1.0;
            return eNoError;
        };
        expectFailure(raw, eErrorInvalidParam);
    }
}

TEST(NLoptSolver, HandlesCallbackFailures)
{
    NLOPT_SOLVER_GUARD();

    {
        auto* raw = new OptTestProblem();
        raw->numVariable = 1;
        raw->numConstraintEq = 0;
        raw->numConstraintIneq = 0;
        raw->boundsEnabled = true;
        raw->boundsCallback = [](NLPBounds& bounds) -> errc_t {
            bounds.variable().lower()[0] = -1.0;
            bounds.variable().upper()[0] = 1.0;
            return eNoError;
        };
        raw->initialGuessEnabled = true;
        raw->initialGuessCallback = [](NLPVector& x) -> errc_t {
            x[0] = 0.0;
            return eNoError;
        };
        raw->fitnessCallback = [](NLPConstVector&, double*, NLPVector&) -> errc_t {
            return eErrorInvalidParam;
        };
        NLPProblem problem(raw);
        std::vector<double> xopt;
        EXPECT_EQ(solver->solve(problem, xopt), eError);
        EXPECT_TRUE(xopt.empty());
    }
    {
        auto* raw = new OptTestProblem();
        raw->numVariable = 1;
        raw->numConstraintEq = 0;
        raw->numConstraintIneq = 0;
        raw->boundsEnabled = true;
        raw->boundsCallback = [](NLPBounds& bounds) -> errc_t {
            bounds.variable().lower()[0] = -1.0;
            bounds.variable().upper()[0] = 1.0;
            return eNoError;
        };
        raw->gradientEnabled = true;
        raw->gradientError = eErrorInvalidParam;
        raw->initialGuessEnabled = true;
        raw->initialGuessCallback = [](NLPVector& x) -> errc_t {
            x[0] = 0.0;
            return eNoError;
        };
        raw->fitnessCallback = [](NLPConstVector& x, double* objective, NLPVector&) -> errc_t {
            if (objective)
                *objective = (x[0] - 0.3) * (x[0] - 0.3);
            return eNoError;
        };
        NLPProblem problem(raw);
        std::vector<double> xopt;
        EXPECT_EQ(solver->solve(problem, xopt), eError);
        EXPECT_TRUE(xopt.empty());
    }
    {
        auto* raw = new OptTestProblem();
        raw->numVariable = 1;
        raw->numConstraintEq = 0;
        raw->numConstraintIneq = 1;
        raw->initialGuessEnabled = true;
        raw->initialGuessCallback = [](NLPVector& x) -> errc_t {
            x[0] = 0.0;
            return eNoError;
        };
        raw->fitnessCallback = [](NLPConstVector&, double*, NLPVector& constraints) -> errc_t {
            if (!constraints.empty())
                return eErrorInvalidParam;
            return eNoError;
        };
        NLPProblem problem(raw);
        std::vector<double> xopt;
        EXPECT_EQ(solver->solve(problem, xopt), eError);
        EXPECT_TRUE(xopt.empty());
    }
    {
        auto* raw = new OptTestProblem();
        raw->numVariable = 1;
        raw->numConstraintEq = 1;
        raw->numConstraintIneq = 0;
        raw->gradientEnabled = true;
        raw->gradientCallback = [](NLPConstVector& x, NLPVector& grad) -> errc_t {
            grad[0] = 2.0 * x[0];
            return eNoError;
        };
        raw->jacobiEnabled = true;
        raw->jacobiSparsityEnabled = true;
        raw->jacobiError = eErrorInvalidParam;
        raw->sparsityConstraint = {0};
        raw->sparsityVariable = {0};
        raw->jacobiCallback = [](NLPConstVector&, int, int nnz, double* values) -> errc_t {
            for (int i = 0; i < nnz; ++i)
                values[i] = 1.0;
            return eNoError;
        };
        raw->initialGuessEnabled = true;
        raw->initialGuessCallback = [](NLPVector& x) -> errc_t {
            x[0] = 0.0;
            return eNoError;
        };
        raw->fitnessCallback = [](NLPConstVector& x, double* objective, NLPVector& constraints) -> errc_t {
            if (objective)
                *objective = x[0] * x[0];
            if (!constraints.empty())
                constraints[0] = x[0];
            return eNoError;
        };
        NLPProblem problem(raw);
        std::vector<double> xopt;
        EXPECT_EQ(solver->solve(problem, xopt), eError);
        EXPECT_TRUE(xopt.empty());
    }
}

GTEST_MAIN()

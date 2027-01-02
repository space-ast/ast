#include "ast/AstTestMacro.h"
#include "ast/NLPProblem.hpp"
#include "ast/NLPSolverProvider.hpp"
#include "OptTestProblem.hpp"

#include <cmath>
#include <memory>
#include <string>
#include <vector>

AST_USING_NAMESPACE

namespace {

#ifdef AST_TEST_IPOPT_PLUGIN_ENABLED
#define IPOPT_SOLVER_GUARD()                                                                    \
    std::unique_ptr<NLPSolver> solver(aNLPNewSolver("ipopt"));                                 \
    ASSERT_NE(solver.get(), nullptr) << "AstPluginIpopt 已启用，但创建 IPOPT 求解器失败";
#else
#define IPOPT_SOLVER_GUARD()                                                                    \
    std::unique_ptr<NLPSolver> solver;                                                         \
    GTEST_SKIP() << "当前构建配置未启用 AstPluginIpopt，跳过 IPOPT 插件测试";
#endif

OptTestProblem* makeStandardProblem()
{
    auto* problem = new OptTestProblem();
    problem->problemName = "quadratic";
    problem->boundsEnabled = true;
    problem->gradientEnabled = true;
    problem->jacobiEnabled = true;
    problem->jacobiSparsityEnabled = true;
    problem->initialGuessEnabled = true;
    return problem;
}

} // namespace

TEST(IpoptSolver, OptionsAndVerbosity)
{
    IPOPT_SOLVER_GUARD();
    EXPECT_EQ(solver->name(), std::string("ipopt"));

    int intValue = -1;
    double realValue = 0.0;

    EXPECT_EQ(solver->setOptionInt("", 1), eErrorInvalidParam);
    EXPECT_EQ(solver->setOptionReal("", 1.0), eErrorInvalidParam);
    EXPECT_EQ(solver->getOptionInt("", intValue), eErrorInvalidParam);
    EXPECT_EQ(solver->getOptionReal("", realValue), eErrorInvalidParam);

    EXPECT_EQ(solver->getOptionInt("max_iter", intValue), eNoError);
    EXPECT_GT(intValue, 0);
    EXPECT_EQ(solver->getOptionInt("tol", intValue), eErrorInvalidParam);
    EXPECT_EQ(solver->getOptionInt("not_an_option", intValue), eErrorNotFound);
    EXPECT_EQ(solver->getOptionReal("tol", realValue), eNoError);
    EXPECT_GT(realValue, 0.0);
    EXPECT_EQ(solver->getOptionReal("max_iter", realValue), eErrorInvalidParam);
    EXPECT_EQ(solver->getOptionReal("not_an_option", realValue), eErrorNotFound);

    EXPECT_EQ(solver->setOptionInt("tol", 1), eErrorInvalidParam);
    EXPECT_EQ(solver->setOptionReal("max_iter", 1.0), eErrorInvalidParam);
    EXPECT_EQ(solver->setOptionInt("max_iter", 5000), eNoError);
    EXPECT_EQ(solver->getOptionInt("max_iter", intValue), eNoError);
    EXPECT_EQ(intValue, 5000);
    EXPECT_EQ(solver->setOptionReal("tol", 1e-6), eNoError);
    EXPECT_EQ(solver->getOptionReal("tol", realValue), eNoError);
    EXPECT_DOUBLE_EQ(realValue, 1e-6);

    EXPECT_EQ(solver->setOptionInt("print_level", 0), eNoError);
    EXPECT_EQ(solver->getOptionInt("print_level", intValue), eNoError);
    EXPECT_EQ(intValue, 0);

    NLPProblem problem(makeStandardProblem());
    std::vector<double> xopt;
    EXPECT_EQ(solver->solve(problem, xopt), eNoError);
    ASSERT_EQ(xopt.size(), 2u);

    EXPECT_EQ(solver->setOptionInt("print_level", 1), eNoError);
    xopt.clear();
    EXPECT_EQ(solver->solve(problem, xopt), eNoError);
    EXPECT_EQ(xopt.size(), 2u);

    EXPECT_EQ(solver->setVerbose(false), eNoError);
    xopt.clear();
    EXPECT_EQ(solver->solve(problem, xopt), eNoError);
    EXPECT_EQ(xopt.size(), 2u);

    EXPECT_EQ(solver->setVerbose(true), eNoError);
    EXPECT_EQ(solver->setVerbose(false), eNoError);

    std::vector<double> ignored{1.0, 2.0};
    EXPECT_EQ(solver->setOptionInt("max_iter", 1), eNoError);
    EXPECT_EQ(solver->solve(problem, ignored), eErrorMaxIter);
}

TEST(IpoptSolver, DenseJacobianAndDefaultInitialGuess)
{
    IPOPT_SOLVER_GUARD();
    auto* raw = makeStandardProblem();
    raw->jacobiSparsityEnabled = false;
    raw->initialGuessEnabled = false;
    NLPProblem problem(raw);

    std::vector<double> xopt;
    EXPECT_EQ(solver->solve(problem, xopt), eNoError);
    ASSERT_EQ(xopt.size(), 2u);
    EXPECT_TRUE(std::isfinite(xopt[0]));
    EXPECT_TRUE(std::isfinite(xopt[1]));
    EXPECT_NEAR(xopt[0] * xopt[0] + xopt[1] - 1.0, 0.0, 1e-5);
    EXPECT_GE(xopt[0], -1.0 - 1e-5);
    EXPECT_LE(xopt[0], 1.0 + 1e-5);
    EXPECT_GE(xopt[1], -1e-5);
    EXPECT_LE(xopt[1], 1.0 + 1e-5);
}

TEST(IpoptSolver, FiniteDifferenceSolve)
{
    IPOPT_SOLVER_GUARD();
    auto* raw = makeStandardProblem();
    raw->gradientEnabled = false;
    raw->jacobiEnabled = false;
    raw->jacobiSparsityEnabled = false;
    NLPProblem problem(raw);

    std::vector<double> xopt;
    EXPECT_EQ(solver->solve(problem, xopt), eNoError);
    ASSERT_EQ(xopt.size(), 2u);
    EXPECT_NEAR(-(xopt[1] - 2.0) * (xopt[1] - 2.0), -4.0, 1e-4);
}

TEST(IpoptSolver, RejectsInvalidProblemDefinitions)
{
    IPOPT_SOLVER_GUARD();

    auto expectFailure = [&](OptTestProblem* raw) {
        NLPProblem problem(raw);
        std::vector<double> xopt;
        EXPECT_NE(solver->solve(problem, xopt), eNoError);
        EXPECT_TRUE(xopt.empty());
    };

    {
        auto* raw = makeStandardProblem();
        raw->infoError = eErrorInvalidParam;
        expectFailure(raw);
    }
    {
        auto* raw = makeStandardProblem();
        raw->numObjective = 2;
        expectFailure(raw);
    }
    {
        auto* raw = makeStandardProblem();
        raw->numVariable = 0;
        expectFailure(raw);
    }
    {
        auto* raw = makeStandardProblem();
        raw->boundsError = eErrorInvalidParam;
        expectFailure(raw);
    }
    {
        auto* raw = makeStandardProblem();
        raw->jacobiSparsityError = eErrorInvalidParam;
        expectFailure(raw);
    }
    {
        auto* raw = makeStandardProblem();
        raw->sparsityConstraint = {0};
        raw->sparsityVariable = {0, 1};
        expectFailure(raw);
    }
    {
        auto* raw = makeStandardProblem();
        raw->sparsityConstraint = {5};
        raw->sparsityVariable = {0};
        expectFailure(raw);
    }
}

TEST(IpoptSolver, HandlesCallbackFailures)
{
    IPOPT_SOLVER_GUARD();

    {
        auto* raw = makeStandardProblem();
        raw->fitnessCallback = [](NLPConstVector&, double* objective, NLPVector& constraints) -> errc_t {
            if (objective != nullptr)
                *objective = 0.0;
            if (!constraints.empty())
                return eErrorInvalidParam;
            return eNoError;
        };
        NLPProblem problem(raw);
        std::vector<double> xopt;
        EXPECT_NE(solver->solve(problem, xopt), eNoError);
        EXPECT_TRUE(xopt.empty());
    }
    {
        auto* raw = makeStandardProblem();
        raw->gradientError = eErrorInvalidParam;
        NLPProblem problem(raw);
        std::vector<double> xopt;
        EXPECT_NE(solver->solve(problem, xopt), eNoError);
        EXPECT_TRUE(xopt.empty());
    }
    {
        auto* raw = makeStandardProblem();
        raw->jacobiError = eErrorInvalidParam;
        NLPProblem problem(raw);
        std::vector<double> xopt;
        EXPECT_NE(solver->solve(problem, xopt), eNoError);
        EXPECT_TRUE(xopt.empty());
    }
}

GTEST_MAIN()

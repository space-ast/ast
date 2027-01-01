#include "ast/AstTestMacro.h"
#include "ast/NLPProblem.hpp"
#include "ast/NLPSolverProvider.hpp"
#include "ast/Snopt.hpp"
#include "ast/SnoptAPI.hpp"
#include "OptTestProblem.hpp"

#include <cstring>
#include <memory>
#include <string>
#include <vector>

AST_USING_NAMESPACE

extern "C" {
AST_MOCK_CAPI void aMockSnoptReset(void);
AST_MOCK_CAPI void aMockSnoptSetInfo(long int info);
AST_MOCK_CAPI void aMockSnoptSetOptionError(long int error);
AST_MOCK_CAPI void aMockSnoptSetCallUsrFun(long int enabled);
AST_MOCK_CAPI void aMockSnoptSetWorkspace(long int cw, long int iw, long int rw);
}

namespace {

#define LOAD_SNOPT_MOCK()                                                                       \
    do                                                                                          \
    {                                                                                           \
        aSnopt_Unload();                                                                        \
        ASSERT_NE(aSnopt_Load(AST_LIB_LINKNAME("AstMock")), nullptr);                           \
        aMockSnoptReset();                                                                      \
    } while (false)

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

TEST(SnoptSolver, OptionsAndState)
{
    LOAD_SNOPT_MOCK();
    Snopt solver;
    EXPECT_EQ(solver.name(), std::string("snopt"));

    EXPECT_EQ(solver.setOptionInt("IntOption", 42), eNoError);
    int intValue = 0;
    EXPECT_EQ(solver.getOptionInt("IntOption", intValue), eNoError);
    EXPECT_EQ(intValue, 42);

    EXPECT_EQ(solver.setOptionReal("RealOption", 1.25), eNoError);
    double realValue = 0.0;
    EXPECT_EQ(solver.getOptionReal("RealOption", realValue), eNoError);
    EXPECT_DOUBLE_EQ(realValue, 1.25);

    EXPECT_EQ(solver.setVerbose(true), eNoError);
    EXPECT_EQ(solver.getOptionInt("AnyOption", intValue), eNoError);
    EXPECT_EQ(intValue, 6);
    EXPECT_EQ(solver.setVerbose(false), eNoError);
    EXPECT_EQ(solver.getOptionInt("AnyOption", intValue), eNoError);
    EXPECT_EQ(intValue, 0);

    aMockSnoptSetOptionError(7);
    EXPECT_EQ(solver.setOptionInt("IntOption", 1), eErrorInvalidParam);
    EXPECT_EQ(solver.setOptionReal("RealOption", 1.0), eErrorInvalidParam);
    EXPECT_EQ(solver.getOptionInt("IntOption", intValue), eErrorInvalidParam);
    EXPECT_EQ(solver.getOptionReal("RealOption", realValue), eErrorInvalidParam);
    EXPECT_EQ(solver.setVerbose(true), eErrorInvalidParam);
    aMockSnoptSetOptionError(0);

    aSnopt_Unload();
    EXPECT_EQ(solver.setOptionInt("IntOption", 1), eErrorNotInit);
    EXPECT_EQ(solver.setOptionReal("RealOption", 1.0), eErrorNotInit);
    EXPECT_EQ(solver.getOptionInt("IntOption", intValue), eErrorNotInit);
    EXPECT_EQ(solver.getOptionReal("RealOption", realValue), eErrorNotInit);
    EXPECT_EQ(solver.setVerbose(false), eErrorNotInit);

    std::vector<double> xopt;
    NLPProblem problem(makeStandardProblem());
    EXPECT_EQ(solver.solve(problem, xopt), eErrorNotInit);
    EXPECT_TRUE(xopt.empty());
}

TEST(SnoptSolver, SolveWithDerivativesAndBounds)
{
    LOAD_SNOPT_MOCK();
    aMockSnoptSetWorkspace(600, 700, 800);

    NLPProblem problem(makeStandardProblem());
    Snopt solver;
    std::vector<double> xopt;
    EXPECT_EQ(solver.solve(problem, xopt), eNoError);
    ASSERT_EQ(xopt.size(), 2u);
    EXPECT_DOUBLE_EQ(xopt[0], 1.0);
    EXPECT_DOUBLE_EQ(xopt[1], 0.0);
}

TEST(SnoptSolver, SolveDenseWithoutDerivativesOrGuess)
{
    LOAD_SNOPT_MOCK();
    aMockSnoptSetWorkspace(500, 500, 500);

    auto* raw = makeStandardProblem();
    raw->problemName = "longproblemname";
    raw->boundsEnabled = false;
    raw->gradientEnabled = false;
    raw->jacobiEnabled = false;
    raw->jacobiSparsityEnabled = false;
    raw->initialGuessEnabled = false;
    NLPProblem problem(raw);

    Snopt solver;
    std::vector<double> xopt;
    EXPECT_EQ(solver.solve(problem, xopt), eNoError);
    ASSERT_EQ(xopt.size(), 2u);
}

TEST(SnoptSolver, HandlesSolverFailures)
{
    LOAD_SNOPT_MOCK();
    Snopt solver;

    auto solve = [&](OptTestProblem* raw) -> errc_t {
        NLPProblem problem(raw);
        std::vector<double> xopt;
        return solver.solve(problem, xopt);
    };

    {
        auto* raw = makeStandardProblem();
        raw->infoError = eErrorInvalidParam;
        EXPECT_EQ(solve(raw), eErrorInvalidParam);
    }
    {
        auto* raw = makeStandardProblem();
        raw->numObjective = 2;
        EXPECT_EQ(solve(raw), eErrorUnsupported);
    }
    {
        auto* raw = makeStandardProblem();
        raw->numVariable = 0;
        EXPECT_EQ(solve(raw), eErrorInvalidParam);
    }
    {
        auto* raw = makeStandardProblem();
        raw->boundsError = eErrorInvalidParam;
        EXPECT_EQ(solve(raw), eErrorInvalidParam);
    }
    {
        auto* raw = makeStandardProblem();
        raw->jacobiSparsityError = eErrorInvalidParam;
        EXPECT_EQ(solve(raw), eErrorInvalidParam);
    }
    {
        auto* raw = makeStandardProblem();
        raw->sparsityConstraint = {0};
        raw->sparsityVariable = {0, 1};
        EXPECT_EQ(solve(raw), eErrorInvalidParam);
    }
    {
        auto* raw = makeStandardProblem();
        raw->sparsityConstraint = {5};
        raw->sparsityVariable = {0};
        EXPECT_EQ(solve(raw), eErrorInvalidParam);
    }
    {
        aMockSnoptSetWorkspace(500, 500, 500);
        aMockSnoptSetOptionError(1);
        EXPECT_EQ(solve(makeStandardProblem()), eErrorInvalidParam);
        aMockSnoptSetOptionError(0);
    }
    {
        auto* raw = makeStandardProblem();
        raw->fitnessCallback = [](NLPConstVector&, double* objective, NLPVector&) -> errc_t {
            if (objective)
                return eErrorInvalidParam;
            return eNoError;
        };
        EXPECT_EQ(solve(raw), eErrorInvalidParam);
    }
    {
        auto* raw = makeStandardProblem();
        raw->gradientError = eErrorInvalidParam;
        EXPECT_EQ(solve(raw), eErrorInvalidParam);
    }
    {
        auto* raw = makeStandardProblem();
        raw->jacobiError = eErrorInvalidParam;
        EXPECT_EQ(solve(raw), eErrorInvalidParam);
    }
    {
        aMockSnoptSetInfo(31);
        EXPECT_EQ(solve(makeStandardProblem()), eErrorMaxIter);
        aMockSnoptSetInfo(91);
        EXPECT_EQ(solve(makeStandardProblem()), eErrorInvalidParam);
        aMockSnoptSetInfo(3);
        EXPECT_EQ(solve(makeStandardProblem()), eError);
        aMockSnoptSetInfo(1);
    }
}

TEST(SnoptSolver, InfoMessages)
{
    const long int codes[] = {
        1, 2, 3, 11, 12, 13, 14, 21, 22, 31, 32, 33, 41, 42, 43, 44,
        51, 52, 61, 62, 63, 71, 74, 81, 82, 83, 84, 91, 92, 141, 142, 999
    };
    for (long int code : codes)
    {
        const char* message = Snopt::InfoMessage(code);
        ASSERT_NE(message, nullptr);
        EXPECT_GT(std::strlen(message), 0u);
    }
}

#ifdef AST_TEST_SNOPT_PLUGIN_ENABLED
TEST(SnoptSolver, PluginFactory)
{
    LOAD_SNOPT_MOCK();
    std::unique_ptr<NLPSolver> solver(aNLPNewSolver("snopt"));
    ASSERT_NE(solver.get(), nullptr);
    EXPECT_EQ(solver->name(), std::string("snopt"));
}
#else
TEST(SnoptSolver, PluginFactory)
{
    GTEST_SKIP() << "当前构建配置未启用 AstPluginSnopt，跳过 SNOPT 插件工厂测试";
}
#endif

GTEST_MAIN()

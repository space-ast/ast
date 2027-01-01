#include "ast/AstTestMacro.h"
#include "ast/NLPProblem.hpp"
#include "ast/NLPSolver.hpp"
#include "ast/NLPSolverProvider.hpp"

#include <string>
#include <vector>

AST_USING_NAMESPACE

namespace {

class MinimalProblem : public INLPProblem
{
public:
    errc_t getInfo(NLPInfo& info) const override
    {
        info.numVariable() = 1;
        info.numObjective() = 1;
        info.numConstraintEq() = 1;
        info.numConstraintIneq() = 0;
        return eNoError;
    }

    errc_t evalFitness(NLPConstVector& variables, double* objective, NLPVector& constraints) const override
    {
        if (objective)
            *objective = variables[0] * variables[0];
        if (!constraints.empty())
            constraints[0] = variables[0] - 1.0;
        return eNoError;
    }
};

class MinimalSolver : public NLPSolver
{
public:
    errc_t solve(NLPProblem&, std::vector<double>&) override { return eNoError; }
};

} // namespace

TEST(NLPCore, DefaultProblemInterface)
{
    MinimalProblem problem;
    NLPInfo info;
    EXPECT_EQ(problem.getInfo(info), eNoError);
    EXPECT_EQ(info.getNumVariable(), 1);
    EXPECT_EQ(info.getNumObjective(), 1);
    EXPECT_EQ(info.getNumConstraint(), 1);

    NLPBounds bounds;
    EXPECT_EQ(problem.getBounds(bounds), eErrorNotImplemented);
    EXPECT_FALSE(problem.hasBounds());

    double variable = 0.5;
    double gradient = 0.0;
    NLPConstVector variables(&variable, 1);
    NLPVector gradientView(&gradient, 1);
    EXPECT_EQ(problem.evalGradient(variables, gradientView), eErrorNotImplemented);
    EXPECT_FALSE(problem.hasGradient());

    NLPJacInfo jacobiInfo;
    EXPECT_EQ(problem.getJacobiSparsity(jacobiInfo), eErrorNotImplemented);
    EXPECT_FALSE(problem.hasJacobiSparsity());
    double jacobiValue = 0.0;
    EXPECT_EQ(problem.evalJacobi(variables, 1, 1, &jacobiValue), eErrorNotImplemented);
    EXPECT_FALSE(problem.hasJacobi());

    NLPVector initialGuess(&variable, 1);
    EXPECT_EQ(problem.getInitialGuess(initialGuess), eErrorNotImplemented);
    EXPECT_FALSE(problem.hasInitialGuess());
}

TEST(NLPCore, DefaultSolverInterface)
{
    MinimalSolver solver;
    EXPECT_FALSE(solver.name().empty());
    EXPECT_EQ(solver.setVerbose(true), eErrorUnsupported);

    int intValue = 0;
    double realValue = 0.0;
    EXPECT_EQ(solver.setOptionInt("int", 1), eErrorUnsupported);
    EXPECT_EQ(solver.getOptionInt("int", intValue), eErrorUnsupported);
    EXPECT_EQ(solver.setOptionReal("real", 1.0), eErrorUnsupported);
    EXPECT_EQ(solver.getOptionReal("real", realValue), eErrorUnsupported);
}

TEST(NLPCore, WrapperDefaults)
{
    NLPProblem problem(new MinimalProblem());

    double variable = 0.5;
    double objective = 0.0;
    double constraint = 0.0;
    NLPConstVector variables(&variable, 1);
    NLPVector constraintView(&constraint, 1);
    EXPECT_EQ(problem.evalFitness(variables, &objective, constraintView), eNoError);
    EXPECT_DOUBLE_EQ(objective, 0.25);
    EXPECT_DOUBLE_EQ(constraint, -0.5);

    EXPECT_EQ(problem.evalObjective(0, &variable, &objective), eErrorInvalidParam);
    EXPECT_EQ(problem.evalObjective(1, &variable, &objective), eNoError);

    double variableLower = 0.0;
    double variableUpper = 0.0;
    double constraintLower = 0.0;
    double constraintUpper = 0.0;
    NLPBounds bounds;
    bounds.variable().lower() = NLPVector(&variableLower, 1);
    bounds.variable().upper() = NLPVector(&variableUpper, 1);
    bounds.constraint().lower() = NLPVector(&constraintLower, 1);
    bounds.constraint().upper() = NLPVector(&constraintUpper, 1);
    EXPECT_EQ(problem.getBounds(bounds), eNoError);
    EXPECT_LT(variableLower, 0.0);
    EXPECT_GT(variableUpper, 0.0);
    EXPECT_DOUBLE_EQ(constraintLower, 0.0);
    EXPECT_DOUBLE_EQ(constraintUpper, 0.0);

    NLPInfo info;
    info.name() = "named";
    EXPECT_EQ(info.name(), "named");
}

TEST(NLPCore, UnknownSolverPlugin)
{
    std::vector<std::string> names = aNLPSolverNames();
    (void)names;
    EXPECT_EQ(aNLPNewSolver("definitely_missing_solver"), nullptr);
}

GTEST_MAIN()

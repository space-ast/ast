///
/// @file      testMatrix.cpp
/// @brief     
/// @details   
/// @author    axel
/// @date      2026-05-06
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

#include "ast/Matrix.hpp"
#include "ast/Test.h"

AST_USING_NAMESPACE

TEST(MatrixTest, Basic)
{
    Matrix<double> m(2, 4);
    m(1, 2) = 1.0;
    m(0, 1) = 2;
}


/// @brief 3×3 整型矩阵乘法
TEST(MatrixTest, IntegralMatrixMultiply)
{
    MatrixMN<short, 3, 3> a{};
    MatrixMN<short, 3, 3> b{};
    const MatrixMN<short, 3, 3> c = a * b;
    EXPECT_EQ(c(0, 0), 0);

    MatrixMN<int, 3, 3> d{};
    MatrixMN<int, 3, 3> e{};
    const MatrixMN<int, 3, 3> f = d * e;
    EXPECT_EQ(f(0, 0), 0);
}


GTEST_MAIN()





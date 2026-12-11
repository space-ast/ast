/// @file      testMathOperator.cpp
/// @brief     
/// @details   ~
/// @author    axel
/// @date      15.11.2025
/// @copyright 版权所有 (C) 2025-present, ast项目.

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
 


#include "ast/MathOperator.hpp"
#include "ast/Vector.hpp"
#include "ast/Matrix.hpp"
#include "ast/AstTestMacro.h"
#include <vector>
#include <array>
#include <cstdio>

using namespace _AST math;

TEST(MathOperatorTest, VectorFunction)
{
    AST_USING_NAMESPACE
    // norm
    const double expect = sqrt(9+16+25);
    {
        std::vector<double> a{ 3, 4, 5 };
        double retval = norm(a);
        printf("norm: %lf\n", retval);
        EXPECT_NEAR(retval, expect, 1e-15);
    }
    {
        std::array<double, 3> a{3, 4, 5};
        double retval = norm(a);
        printf("norm: %lf\n", retval);
        EXPECT_NEAR(retval, expect, 1e-15);
    }
    {
        double a[3]{3,4,5};
        double retval = norm(a);
        printf("norm: %lf\n", retval);
        EXPECT_NEAR(retval, expect, 1e-15);
    }
    {
        std::vector<double> a{ 3, 4 };
        double retval = norm(a);
        printf("norm: %lf\n", retval);
        EXPECT_NEAR(retval, 5, 1e-15);
    }
    {
        Vector3d a{3,4,5};
        double retval = norm(a);
        printf("norm: %lf\n", retval);
        EXPECT_NEAR(retval, expect, 1e-15);
    }

    // cross
    {
        double arr1[3]{ 1,2,3 };
        double arr2[3]{ 4,5, 6};
        auto arr = cross(arr1, arr2);
        A_UNUSED(arr);
        nothing();
    }
    {
        double arr1[3]{ 1,2,3 };
        double arr2[3]{ 4,5,6 };
        double arr3[3]{};
        double* a= arr1, *b = arr2;
        cross(arr3, a, b);
        nothing();
    }
    {
        std::vector<double> arr1{1,2, 3};
        std::vector<double> arr2{4,5,6};
        auto ret = cross(arr1, arr2);
        nothing();
    }
    {
        std::array<double,3> arr1{ 1,2,3 };
        std::array<double,3> arr2{ 4,5,6 };
        auto ret = cross(arr1, arr2);
        A_UNUSED(ret);
        nothing();
    }
    {
        std::vector<double> arr1{ 1,2,3 };
        std::array<double, 3> arr2{ 4,5,6 };
        auto ret = cross(arr1, arr2);
        A_UNUSED(ret);
        nothing();
    }
    {
        Vector3d a{3,4,5};
        double b[3]{1,2,3};
        auto ret = cross(a, b);
        A_UNUSED(ret);
    }

    // dot
    {
        double a[3]{1,2,3};
        double b[3]{1,2,3};
        double r = dot(a, b);
        A_UNUSED(r);
    }
    {
        std::vector<double> a{1,2,3};
        std::vector<double> b{1,2,3};
        double r = dot(a, b);
        A_UNUSED(r);
    }
    
    // normlized
    {
        double a[3]{1,2,3};
        auto ret = normalized(a);
        A_UNUSED(ret);
        nothing();
    }
    {
        double a[3]{1,2,3};
        double* b = a;
        auto ret = normalized<3>(b);
        A_UNUSED(ret);
        nothing();
    }
}


TEST(MathOperatorTest, VectorOperator)
{
    AST_USING_NAMESPACE
    {
        std::array<double,3> a{1,2,3};
        double b[3]{ 4,5,6 };
        auto ret = a + b;
        A_UNUSED(ret);
        nothing();
    }
    {
        Vector3d vec1{ 1,2,3 };
        Vector3d vec2{ 1,2,-3 };
        auto ret = vec1 + vec2;
        A_UNUSED(ret);
        nothing();
    }
    {
        Vector3d vec1{1,2,3};
        auto ret = vec1 * 2;
        A_UNUSED(ret);
        nothing();
    }
    {
        Vector3d vec1{1,2,3};
        auto ret = vec1 / 2;
        A_UNUSED(ret);
        nothing();
    }
    {
        std::array<int, 3> a{1,2,4},b{4,5,6};
        auto c = a - b;
        A_UNUSED(c);
        nothing();
    }
}

TEST(MathOperatorTest, MatrixOperator)
{
    AST_USING_NAMESPACE

    {
        double a[3][3]{};
        double b[3][3]{};
        auto c = mtimes(a,b);
        A_UNUSED(c);
    }
    {
        Matrix3d mtx1{};
        Matrix3d mtx2{};
        auto mtx3 = mtx1 * mtx2;
        A_UNUSED(mtx3);
    }
    
}

TEST(MathOperatorTest, Example1)
{
    AST_USING_NAMESPACE

    {
        // 使用 std::vector
        std::vector<double> v1 = { 1, 2, 3 };
        std::vector<double> v2 = { 4, 5, 6 };

        double dot_product = dot(v1, v2);           // 点积
        auto cross_product = cross(v1, v2);         // 叉积
        double magnitude = norm(v1);                // 范数
        auto normalized_v = normalized(v1);         // 归一化

        A_UNUSED(dot_product);
        A_UNUSED(cross_product);
        A_UNUSED(magnitude);
        A_UNUSED(normalized_v);
    }

    {
        // 使用原生数组
        double arr1[3] = { 1, 2, 3 };
        double arr2[3] = { 4, 5, 6 };

        auto dot_product = dot(arr1, arr2);
        auto cross_product = cross(arr1, arr2);

        A_UNUSED(dot_product);
        A_UNUSED(cross_product);
    }

    {
        std::vector<double> v = { 1, 2, 3 };

        // 标量运算
        auto v2 = 2.0 * v;      // {2, 4, 6}
        auto v3 = v + v;        // {2, 4, 6}
        auto v4 = v - 1.0;      // {0, 1, 2}

        A_UNUSED(v2);
        A_UNUSED(v3);
        A_UNUSED(v4);
    }
    {
        // 使用 MatrixMN 类
        MatrixMN<double, 2, 3> A = {  };
        MatrixMN<double, 3, 2> B = {  };
        auto C = A * B;  // 2x2 矩阵

        A_UNUSED(C);
    }
    {
        // 使用原生数组
        double A[2][3] = { {1,2,3}, {4,5,6} };
        double B[3][2] = { {7,8}, {9,10}, {11,12} };
        auto C = mtimes(A, B);  // 2x2 矩阵

        A_UNUSED(C);
    }
}

/// @brief 测试归一化的运算是否精确
TEST(MathOperatorTest, NormalizeIntegralVector)
{
    AST_USING_NAMESPACE

    // 整型：结果不能被截断成 0
    VectorN<int, 3> vi{49, 0, 0};
    VectorN<int, 3> ni = vi.normalized();
    EXPECT_EQ(ni[0], 1);
    EXPECT_EQ(ni[1], 0);
    EXPECT_EQ(ni[2], 0);

    // 原地版本：返回模长，分量同样不能变成 0
    VectorN<int, 3> wi{49, 0, 0};
    EXPECT_NEAR(wi.normalize(), 49.0, 1e-15);
    EXPECT_EQ(wi[0], 1);
    EXPECT_EQ(wi[1], 0);
    EXPECT_EQ(wi[2], 0);

    // 浮点：走倒数乘法，结果精确
    Vector3d vd{3.0, 4.0, 0.0};
    const Vector3d nd = vd.normalized();
    EXPECT_EQ(nd[0], 0.6);
    EXPECT_EQ(nd[1], 0.8);
    EXPECT_EQ(nd[2], 0.0);

    Vector3d vd2{49, 0, 0};
    const Vector3d nd2 = vd2.normalized();
    EXPECT_EQ(nd2[0], 1.0);
    EXPECT_EQ(nd2[1], 0.0);
    EXPECT_EQ(nd2[2], 0.0);
}

GTEST_MAIN()
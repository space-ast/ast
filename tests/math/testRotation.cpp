///
/// @file      testRotation.cpp
/// @brief     坐标系旋转类测试
/// @details   MatrixRotation 与 QuaternionRotation 的公开接口一致，
///            每个用例都写成一个函数模板，用两种实现各跑一遍
/// @author    axel
/// @date      2026-12-09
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

#include "ast/Rotation.hpp"
#include "ast/MatrixRotation.hpp"
#include "ast/QuaternionRotation.hpp"
#include "ast/ParamAdapter.hpp"
#include "ast/AngleAxis.hpp"
#include "ast/Quaternion.hpp"
#include "ast/AttitudeConvert.hpp"
#include "ast/Matrix.hpp"
#include "ast/Vector.hpp"
#include "ast/EarthFrame.hpp"
#include "ast/TimePoint.hpp"
#include "ast/Test.h"

#include <cmath>
#include <cstddef>
#include <type_traits>

AST_USING_NAMESPACE

/// Rotation 是按编译期开关选出的别名，必须与开关保持一致
#ifdef AST_USE_QUATERNION_ROTATION
static_assert(std::is_same<Rotation, QuaternionRotation>::value,
              "定义 AST_USE_QUATERNION_ROTATION 后，Rotation 应为 QuaternionRotation");
#else
static_assert(std::is_same<Rotation, MatrixRotation>::value,
              "未定义 AST_USE_QUATERNION_ROTATION 时，Rotation 应为 MatrixRotation");
#endif

/// 两种实现的存储必须与各自的底层类型同尺寸
static_assert(sizeof(MatrixRotation) == sizeof(Matrix3d),
              "MatrixRotation 的尺寸必须等于 Matrix3d");
static_assert(sizeof(QuaternionRotation) == sizeof(Quaternion),
              "QuaternionRotation 的尺寸必须等于 Quaternion");

namespace {

const double kAngle1 = 0.7;                 ///< 一般角度
const double kAngle2 = -1.3;                ///< 负角度，用于验证轴角规约
const double kAngle3 = 2.4;                 ///< 大于 π/2 的角度
const Vector3d kAxis1{0.36, -0.48, 0.8};    ///< 已归一化的斜轴
const Vector3d kAxis2{-0.6, 0.64, 0.48};    ///< 已归一化的斜轴
const Vector3d kAxis3{0.0, 0.0, 1.0};       ///< 坐标轴方向

/// 用于验证向量变换的输入
const Vector3d kVectors[] = {
    {1.0, 0.0, 0.0},
    {0.0, 1.0, 0.0},
    {0.0, 0.0, 1.0},
    {1.0, -2.0, 3.0},
    {-4.0, 5.0, 6.0},
    {0.3, -0.7, 1.1},
};

/// 用例的数值容差
const double kTolerance = 1e-14;

/// 两种实现之间对比的数值容差
/// @note 两者走不同的算法路径，差异要比同一实现内部的用例大一个量级
const double kToleranceCross = 1e-13;

/// 用例输入：一组轴角
struct AngleAxisInput
{
    double angle;
    Vector3d axis;
};

const AngleAxisInput kAngleAxisInputs[] = {
    {kAngle1, kAxis1},
    {kAngle2, kAxis2},
    {kAngle1, kAxis3},
    {kAngle3, kAxis2},
};

/// 绕 +z 轴转 angle 的旋转矩阵（解析解）
/// @note 本项目约定 v' = M * v，故 M = [c s 0; -s c 0; 0 0 1]
Matrix3d rotationZMatrix(double angle)
{
    const double c = std::cos(angle);
    const double s = std::sin(angle);
    return Matrix3d{c, s, 0.0, -s, c, 0.0, 0.0, 0.0, 1.0};
}

/// 取旋转的矩阵表示
template <typename TRotation>
Matrix3d matrixOf(const TRotation& rotation)
{
    return rotation.getMatrix();
}

/// 取旋转的四元数表示
template <typename TRotation>
Quaternion quaternionOf(const TRotation& rotation)
{
    return rotation.getQuaternion();
}

/// 断言两个矩阵逐元素接近
void expectMatrixNear(const Matrix3d& actual, const Matrix3d& expected, double tolerance)
{
    for (size_t i = 0; i < 3; ++i)
        for (size_t j = 0; j < 3; ++j)
            EXPECT_NEAR(actual(i, j), expected(i, j), tolerance);
}

/// 断言两个向量逐分量接近
void expectVectorNear(const Vector3d& actual, const Vector3d& expected, double tolerance)
{
    for (size_t i = 0; i < 3; ++i)
        EXPECT_NEAR(actual[i], expected[i], tolerance);
}

/// 断言两个四元数表示同一个旋转
/// @details 单位四元数 q 与 -q 描述同一个旋转，逐分量比较前先按点积把符号对齐。
void expectQuaternionSameRotation(const Quaternion& actual, const Quaternion& expected, double tolerance)
{
    double dot = 0.0;
    for (size_t i = 0; i < 4; ++i)
        dot += actual[i] * expected[i];
    const double sign = (dot < 0.0) ? -1.0 : 1.0;
    for (size_t i = 0; i < 4; ++i)
        EXPECT_NEAR(actual[i], sign * expected[i], tolerance);
}

/// 单位旋转：矩阵为单位阵，四元数为单位四元数，不改变任何向量
template <typename TRotation>
void testRotationIdentity()
{
    const TRotation identity = TRotation::Identity();

    expectMatrixNear(matrixOf(identity), Matrix3d::Identity(), 0.0);
    expectQuaternionSameRotation(quaternionOf(identity), Quaternion::Identity(), 0.0);
    EXPECT_NEAR(identity.getAngle(), 0.0, 0.0);

    for (const Vector3d& vector : kVectors)
    {
        expectVectorNear(identity.transformVector(vector), vector, 0.0);
        expectVectorNear(identity.transformVectorInv(vector), vector, 0.0);
    }

    expectMatrixNear(matrixOf(identity.inverse()), Matrix3d::Identity(), 0.0);
}

/// 从轴角构造：矩阵与解析结果一致，轴角可以原样取回
template <typename TRotation>
void testRotationConstructFromAngleAxis()
{
    // 解析解，用来确认 v' = M * v 的约定没有被写反
    expectMatrixNear(matrixOf(TRotation(kAngle1, kAxis3)), rotationZMatrix(kAngle1), kTolerance);

    const TRotation rotation(kAngle1, kAxis1);

    // 与 AngleAxis 转出的矩阵一致
    expectMatrixNear(matrixOf(rotation), AngleAxis(kAngle1, kAxis1).toRotationMatrix(), kTolerance);

    // getAngle / getAxis 取回构造时的输入
    EXPECT_NEAR(rotation.getAngle(), kAngle1, kTolerance);
    expectVectorNear(rotation.getAxis(), kAxis1, kTolerance);

    // getAngleAxis 的两个重载结果一致
    double angle = 0.0;
    Vector3d axis;
    rotation.getAngleAxis(angle, axis);
    EXPECT_NEAR(angle, rotation.getAngle(), kTolerance);
    expectVectorNear(axis, rotation.getAxis(), kTolerance);

    AngleAxis angleAxis;
    rotation.getAngleAxis(angleAxis);
    expectMatrixNear(angleAxis.toRotationMatrix(), matrixOf(rotation), kTolerance);

    // 旋转轴在自身旋转下保持不变
    expectVectorNear(rotation.transformVector(kAxis1), kAxis1, kTolerance);

    // 从 AngleAxis 对象构造，与直接给角度和轴等价
    expectMatrixNear(matrixOf(TRotation(AngleAxis(kAngle1, kAxis1))), matrixOf(rotation), 0.0);
}

/// 从矩阵构造：矩阵原样保留，来回转换稳定
template <typename TRotation>
void testRotationConstructFromMatrix()
{
    const Matrix3d reference = AngleAxis(kAngle1, kAxis1).toRotationMatrix();
    const TRotation rotation(reference);

    // 矩阵实现下是精确保存，四元数实现下经四元数重建，误差在 1e-16 量级
    expectMatrixNear(matrixOf(rotation), reference, kTolerance);

    // 矩阵 → 旋转 → 矩阵 应当稳定
    expectMatrixNear(matrixOf(TRotation(matrixOf(rotation))), reference, kTolerance);

    // 转置矩阵对应逆旋转
    Matrix3d transposed;
    for (size_t i = 0; i < 3; ++i)
        for (size_t j = 0; j < 3; ++j)
            transposed(i, j) = reference(j, i);
    expectMatrixNear(matrixOf(TRotation(transposed)), matrixOf(rotation.inverse()), kTolerance);
}

/// 从四元数构造：四元数可原样取回，矩阵与四元数转出的矩阵一致
template <typename TRotation>
void testRotationConstructFromQuaternion()
{
    Quaternion quaternion;
    aAngleAxisToQuat(AngleAxis(kAngle2, kAxis2), quaternion);

    const TRotation rotation(quaternion);

    expectQuaternionSameRotation(quaternionOf(rotation), quaternion, kTolerance);
    expectMatrixNear(matrixOf(rotation), quaternion.toRotationMatrix(), kTolerance);
}

/// 三种 set 接口应当与对应的构造函数等价
template <typename TRotation>
void testRotationSetters()
{
    const TRotation reference(kAngle1, kAxis1);

    // 默认构造后填值：aJ2000ToECFTransform 等既有接口的典型用法
    TRotation byMatrix;
    byMatrix.setMatrix(matrixOf(reference));
    expectMatrixNear(matrixOf(byMatrix), matrixOf(reference), kTolerance);

    TRotation byQuaternion;
    byQuaternion.setQuaternion(quaternionOf(reference));
    expectMatrixNear(matrixOf(byQuaternion), matrixOf(reference), kTolerance);
    expectQuaternionSameRotation(quaternionOf(byQuaternion), quaternionOf(reference), kTolerance);

    TRotation byAngle;
    byAngle.setAngleAxis(kAngle1, kAxis1);
    expectMatrixNear(matrixOf(byAngle), matrixOf(reference), kTolerance);

    TRotation byAngleAxis;
    byAngleAxis.setAngleAxis(AngleAxis(kAngle1, kAxis1));
    expectMatrixNear(matrixOf(byAngleAxis), matrixOf(reference), kTolerance);

    // matrix() 与 getMatrix() 等价（非常量 matrix() 是 protected，这里用 const 对象）
    const TRotation& constReference = reference;
    expectMatrixNear(constReference.matrix(), matrixOf(reference), 0.0);
}

/// 组合旋转：先应用当前旋转，再应用下一个旋转
template <typename TRotation>
void testRotationCompose()
{
    const TRotation first(kAngle1, kAxis1);
    const TRotation second(kAngle2, kAxis2);
    const TRotation third(kAngle3, kAxis3);

    // 组合结果对应的矩阵是 next.matrix() * matrix()
    const TRotation composed = first.composed(second);
    expectMatrixNear(matrixOf(composed), matrixOf(second) * matrixOf(first), kTolerance);

    // composed / compose / operator* / operator*= 四种写法等价
    TRotation composedInPlace = first;
    composedInPlace.compose(second);
    expectMatrixNear(matrixOf(composedInPlace), matrixOf(composed), kTolerance);

    expectMatrixNear(matrixOf(first * second), matrixOf(composed), kTolerance);

    TRotation composedByOperator = first;
    composedByOperator *= second;
    expectMatrixNear(matrixOf(composedByOperator), matrixOf(composed), kTolerance);

    // 语义：组合旋转等价于依次变换向量
    for (const Vector3d& vector : kVectors)
    {
        const Vector3d sequentially = second.transformVector(first.transformVector(vector));
        expectVectorNear(composed.transformVector(vector), sequentially, kToleranceCross);
    }

    // 组合满足结合律
    expectMatrixNear(matrixOf((first * second) * third), matrixOf(first * (second * third)), kTolerance);
}

/// 求逆：与自身组合得到单位旋转，逆矩阵是转置
template <typename TRotation>
void testRotationInverse()
{
    const TRotation rotation(kAngle1, kAxis1);

    expectMatrixNear(matrixOf(rotation.composed(rotation.inverse())), Matrix3d::Identity(), kTolerance);
    expectMatrixNear(matrixOf(rotation.inverse().composed(rotation)), Matrix3d::Identity(), kTolerance);

    // getInverse 与 inverse 等价
    TRotation inversed;
    rotation.getInverse(inversed);
    expectMatrixNear(matrixOf(inversed), matrixOf(rotation.inverse()), kTolerance);

    // 求逆两次回到原旋转
    expectMatrixNear(matrixOf(rotation.inverse().inverse()), matrixOf(rotation), kTolerance);

    // 逆旋转的矩阵是转置
    const Matrix3d matrix = matrixOf(rotation);
    const Matrix3d inverseMatrix = matrixOf(rotation.inverse());
    for (size_t i = 0; i < 3; ++i)
        for (size_t j = 0; j < 3; ++j)
            EXPECT_NEAR(inverseMatrix(i, j), matrix(j, i), kTolerance);

    // transformVectorInv 等价于 inverse().transformVector
    for (const Vector3d& vector : kVectors)
        expectVectorNear(rotation.transformVectorInv(vector),
                         rotation.inverse().transformVector(vector), kTolerance);

    // 逆旋转的角度不变，轴反向
    EXPECT_NEAR(rotation.inverse().getAngle(), rotation.getAngle(), kTolerance);
    expectVectorNear(rotation.inverse().getAxis(), rotation.getAxis() * -1.0, kTolerance);
}

/// 向量变换：与矩阵乘向量一致，保长度、保夹角
template <typename TRotation>
void testRotationTransformVector()
{
    const TRotation rotation(kAngle1, kAxis1);
    const Matrix3d matrix = matrixOf(rotation);

    for (const Vector3d& vector : kVectors)
    {
        const Vector3d transformed = rotation.transformVector(vector);
        expectVectorNear(transformed, matrix * vector, kToleranceCross);

        // 出参重载与返回值重载一致
        Vector3d out;
        rotation.transformVector(vector, out);
        expectVectorNear(out, transformed, 0.0);

        Vector3d outInv;
        rotation.transformVectorInv(vector, outInv);
        expectVectorNear(outInv, rotation.transformVectorInv(vector), 0.0);

        // 旋转保长度，且正变换后再逆变换回到原向量
        EXPECT_NEAR(transformed.norm(), vector.norm(), kToleranceCross);
        expectVectorNear(rotation.transformVectorInv(transformed), vector, kToleranceCross);
    }

    // 旋转保两向量的夹角
    const Vector3d first = kVectors[3];
    const Vector3d second = kVectors[4];
    EXPECT_NEAR(rotation.transformVector(first).dot(rotation.transformVector(second)),
                first.dot(second), kToleranceCross);
}

/// 轴角互转：取回的轴角重新设回去应当复现原旋转
/// @details 取回的角度会被规约到 [0, π] 或 (π, 2π)，轴的方向随之取反，
///          因此比较矩阵而不是比较角度和轴的数值。
template <typename TRotation>
void testRotationAngleAxisRoundTrip()
{
    for (const AngleAxisInput& input : kAngleAxisInputs)
    {
        const TRotation rotation(input.angle, input.axis);

        AngleAxis angleAxis;
        rotation.getAngleAxis(angleAxis);
        expectMatrixNear(matrixOf(TRotation(angleAxis)), matrixOf(rotation), kTolerance);

        // 两个重载取出的轴角一致
        double angle = 0.0;
        Vector3d axis;
        rotation.getAngleAxis(angle, axis);
        EXPECT_NEAR(angle, angleAxis.angle(), kTolerance);
        expectVectorNear(axis, angleAxis.axis(), kTolerance);

        // setAngleAxis 与构造函数等价
        TRotation reset;
        reset.setAngleAxis(angleAxis);
        expectMatrixNear(matrixOf(reset), matrixOf(rotation), kTolerance);

        // 旋转轴在自身旋转下保持不变
        expectVectorNear(rotation.transformVector(angleAxis.axis()), angleAxis.axis(), kTolerance);
    }
}

/// ParamAdapter：把旋转对象当作 Matrix3d 输出参数使用
/// @details 矩阵实现下适配器直接绑定内部矩阵，四元数实现下先写临时矩阵、
///          再在适配器析构时回写；从调用方看两种实现的行为必须一致。
template <typename TRotation>
void testRotationParamAdapterAsMatrixOutput()
{
    TRotation rotation;
    aRotationZMatrix(kAngle1, adapter<Matrix3d>(rotation));

    expectMatrixNear(matrixOf(rotation), rotationZMatrix(kAngle1), kTolerance);
    EXPECT_NEAR(rotation.getAngle(), kAngle1, kTolerance);
}

/// 以 MatrixRotation& 为输出参数的接口（模拟 aJ2000ToECFTransform 这类签名）
void writeRotationZ(double angle, MatrixRotation& rotation)
{
    aRotationZMatrix(angle, adapter<Matrix3d>(rotation));
}

/// 以 QuaternionRotation& 为输出参数的接口
void writeRotationZ(double angle, QuaternionRotation& rotation)
{
    aRotationZMatrix(angle, adapter<Matrix3d>(rotation));
}

} // namespace

// -----------------------------------------------------------------------------
// 同一套用例用两种实现各跑一次
// -----------------------------------------------------------------------------

/// 把一个用例函数模板展开成两个 TEST，用例名里带上实现名，失败时能区分是哪种实现
#define _AST_TEST_ROTATION_IMPL(NAME)           \
    TEST(RotationTest, MatrixRotation_##NAME)  \
    {                                          \
        testRotation##NAME<MatrixRotation>();  \
    }                                          \
    TEST(RotationTest, QuaternionRotation_##NAME) \
    {                                          \
        testRotation##NAME<QuaternionRotation>(); \
    }

_AST_TEST_ROTATION_IMPL(Identity)
_AST_TEST_ROTATION_IMPL(ConstructFromAngleAxis)
_AST_TEST_ROTATION_IMPL(ConstructFromMatrix)
_AST_TEST_ROTATION_IMPL(ConstructFromQuaternion)
_AST_TEST_ROTATION_IMPL(Setters)
_AST_TEST_ROTATION_IMPL(Compose)
_AST_TEST_ROTATION_IMPL(Inverse)
_AST_TEST_ROTATION_IMPL(TransformVector)
_AST_TEST_ROTATION_IMPL(AngleAxisRoundTrip)
_AST_TEST_ROTATION_IMPL(ParamAdapterAsMatrixOutput)

// -----------------------------------------------------------------------------
// 两种实现之间的一致性
// -----------------------------------------------------------------------------

/// 相同的输入、相同的操作，两种实现应当给出相同的结果
TEST(RotationTest, ImplementationsAgree)
{
    const MatrixRotation matrixImpl(kAngle1, kAxis1);
    const QuaternionRotation quaternionImpl(kAngle1, kAxis1);

    // 基本表示
    expectMatrixNear(matrixImpl.getMatrix(), quaternionImpl.getMatrix(), kToleranceCross);
    expectQuaternionSameRotation(matrixImpl.getQuaternion(), quaternionImpl.getQuaternion(), kToleranceCross);
    EXPECT_NEAR(matrixImpl.getAngle(), quaternionImpl.getAngle(), kToleranceCross);
    expectVectorNear(matrixImpl.getAxis(), quaternionImpl.getAxis(), kToleranceCross);

    // 组合
    const MatrixRotation matrixNext(kAngle2, kAxis2);
    const QuaternionRotation quaternionNext(kAngle2, kAxis2);
    expectMatrixNear(matrixImpl.composed(matrixNext).getMatrix(),
                     quaternionImpl.composed(quaternionNext).getMatrix(), kToleranceCross);

    // 求逆
    expectMatrixNear(matrixImpl.inverse().getMatrix(), quaternionImpl.inverse().getMatrix(), kToleranceCross);

    // 向量变换与组合后的向量变换
    for (const Vector3d& vector : kVectors)
    {
        expectVectorNear(matrixImpl.transformVector(vector), quaternionImpl.transformVector(vector), kToleranceCross);
        expectVectorNear(matrixImpl.transformVectorInv(vector), quaternionImpl.transformVectorInv(vector), kToleranceCross);
        expectVectorNear(matrixImpl.composed(matrixNext).transformVector(vector),
                         quaternionImpl.composed(quaternionNext).transformVector(vector), kToleranceCross);
    }
}

/// 既有的坐标系变换接口：矩阵实现与四元数实现描述同一个旋转
TEST(RotationTest, FrameTransformAgreesAcrossImplementations)
{
    const TimePoint tp = TimePoint::FromUTC(2020, 1, 2, 3, 4, 5.0);

    // 显式算出矩阵，两种实现都以它为输入
    Matrix3d matrix;
    aJ2000ToECFMatrix(tp, matrix);

    const MatrixRotation matrixRotation(matrix);
    const QuaternionRotation quaternionRotation(matrix);
    expectMatrixNear(matrixRotation.getMatrix(), quaternionRotation.getMatrix(), kToleranceCross);

    // 按当前配置选出的 Rotation 承接同一个接口，结果应与上面的矩阵一致
    Rotation rotation;
    aJ2000ToECFTransform(tp, rotation);
    expectMatrixNear(rotation.getMatrix(), matrix, kToleranceCross);
}

// -----------------------------------------------------------------------------
// ParamAdapter 的两个方向
// -----------------------------------------------------------------------------

/// ParamAdapter<MatrixRotation, Matrix3d> 按内存重解释，外部矩阵与旋转对象共享同一块存储
TEST(RotationTest, ParamAdapter_MatrixSharedStorage)
{
    Matrix3d matrix = Matrix3d::Identity();
    writeRotationZ(kAngle1, adapter<MatrixRotation>(matrix));

    expectMatrixNear(matrix, rotationZMatrix(kAngle1), kTolerance);
}

/// ParamAdapter<QuaternionRotation, Matrix3d> 持有临时旋转对象，
/// 在整条语句结束时把四元数写回外部矩阵
TEST(RotationTest, ParamAdapter_QuaternionWritesBack)
{
    Matrix3d matrix = Matrix3d::Identity();
    writeRotationZ(kAngle1, adapter<QuaternionRotation>(matrix));

    expectMatrixNear(matrix, rotationZMatrix(kAngle1), kTolerance);
}

GTEST_MAIN()

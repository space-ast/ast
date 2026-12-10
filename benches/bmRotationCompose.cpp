///
/// @file      bmRotationCompose.cpp
/// @brief     MatrixRotation 与 QuaternionRotation 组合旋转性能对比
/// @details   对比两种坐标系旋转实现的 compose 函数耗时。
///            两者语义一致（先应用当前旋转，再应用下一个旋转），
///            矩阵实现内部是一次 3x3 矩阵乘法，四元数实现内部是一次四元数乘法。
/// @note      compose 是原地累加，每次迭代都基于上一次的结果，
///            所以这里测到的是组合的延迟加对象读写开销，而不是纯粹的乘法吞吐。
///            需要看吞吐对比请参考 bmMatrixQuaternionMultiply。
/// @author    axel
/// @date      2026-12-09
/// @copyright 版权所有 (C) 2026-present, ast项目.
///
/// ast项目（https://github.com/space-ast/ast）
/// 本项目基于 Apache 2.0 开源许可证分发。
/// 您可在遵守许可证条款的前提下使用、修改和分发本软件。
/// 许可证全文请见：
/// 
///    http://www.apache.org/licenses/LICENSE-2.0
/// 
/// 重要须知：
/// 软件按"现有状态"提供，无任何明示或暗示的担保条件。
/// 除非法律要求或书面同意，作者与贡献者不承担任何责任。
/// 使用本软件所产生的风险，需由您自行承担。

#include "ast/MatrixRotation.hpp"
#include "ast/QuaternionRotation.hpp"
#include "ast/AngleAxis.hpp"
#include <benchmark/benchmark.h>

AST_USING_NAMESPACE


/// 输入放在全局而非函数局部：配合 benchmark::DoNotOptimize 的内存屏障，
/// 编译器才无法把每次迭代都相同的乘法提升到循环外，
/// 否则测到的只是空循环的开销。
static Matrix3d g_matrixLeft;
static Matrix3d g_matrixRight;
static Quaternion g_quatLeft;
static Quaternion g_quatRight;
static MatrixRotation g_matrixRotation;
static MatrixRotation g_matrixNext;
static QuaternionRotation g_quaternionRotation;
static QuaternionRotation g_quaternionNext;

/// @brief 用轴角在运行时生成输入
/// @details 输入不是编译期常量，避免整个组合过程被常量折叠
static void initBenchmarkInputs()
{
    const AngleAxis aaRotation(0.7, Vector3d{0.36, -0.48, 0.8});
    const AngleAxis aaNext(-1.3, Vector3d{-0.6, 0.64, 0.48});
    g_matrixRotation = MatrixRotation(aaRotation);
    g_matrixNext = MatrixRotation(aaNext);
    g_quaternionRotation = QuaternionRotation(aaRotation);
    g_quaternionNext = QuaternionRotation(aaNext);

    const AngleAxis aaLeft(0.7, Vector3d{0.36, -0.48, 0.8});
    const AngleAxis aaRight(-1.3, Vector3d{-0.6, 0.64, 0.48});
    g_matrixLeft = aaLeft.toRotationMatrix();
    g_matrixRight = aaRight.toRotationMatrix();
    aAngleAxisToQuat(aaLeft, g_quatLeft);
    aAngleAxisToQuat(aaRight, g_quatRight);
}


/// @brief 3x3 旋转矩阵乘法
static void bmMatrixMultiply(benchmark::State& state)
{
    initBenchmarkInputs();
    Matrix3d result;
    for (auto _ : state)
    {
        result = g_matrixLeft * g_matrixRight;
        benchmark::DoNotOptimize(result);
    }
}
BENCHMARK(bmMatrixMultiply);


/// @brief 四元数乘法
static void bmQuaternionMultiply(benchmark::State& state)
{
    initBenchmarkInputs();
    Quaternion result;
    for (auto _ : state)
    {
        result = g_quatLeft * g_quatRight;
        benchmark::DoNotOptimize(result);
    }
}
BENCHMARK(bmQuaternionMultiply);


/// @brief 基于旋转矩阵的组合旋转
static void bmMatrixRotationCompose(benchmark::State& state)
{
    initBenchmarkInputs();
    MatrixRotation result{};
    for (auto _ : state)
    {
        result = g_matrixRotation.composed(g_matrixNext);
        benchmark::DoNotOptimize(result);
    }
}
BENCHMARK(bmMatrixRotationCompose);


/// @brief 基于四元数的组合旋转
static void bmQuaternionRotationCompose(benchmark::State& state)
{
    initBenchmarkInputs();
    QuaternionRotation result{};
    for (auto _ : state)
    {
        result = g_quaternionRotation.composed(g_quaternionNext);
        benchmark::DoNotOptimize(result);
    }
}
BENCHMARK(bmQuaternionRotationCompose);


BENCHMARK_MAIN();

///
/// @file      MathOperator.hpp
/// @brief     定义向量运算实用函数
/// @details   ~
/// @author    axel
/// @date      15.11.2025
/// @copyright 版权所有 (C) 2025-present, ast项目.
///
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
 
#pragma once
 
#include "AstGlobal.h"
#include <cmath>        // for sqrt
#include <assert.h>     // for assert
#include <type_traits>  // for std::is_pointer
#include <array>        // for std::array
#include <iterator>     // for std::size in C++17
#include <cassert>      // for assert

namespace Eigen
{
    template <typename Scalar_, int Rows_, int Cols_, int Options_, int MaxRows_, int MaxCols_>
    class Matrix;
}

AST_NAMESPACE_BEGIN

#ifndef A_LIKELY
#   define A_LIKELY(expr)   (expr)
#endif


typedef std::array<double, 3> array3d;
typedef std::array<double, 6> array6d;


/*!
   @addtogroup Array
   @{
*/

template<typename _Scalar, size_t Row, size_t Col>
class MatrixMN;

template<typename MatrixType>
class TransposeMatrix;

/// @ingroup Vector
/// @brief  提供向量运算相关的函数
/// @note
/// 采用模板函数实现向量运算，只要类型支持标准化的接口即可使用这些函数
///
/// 一般来说，用于向量运算的类型都能支持随机访问，
/// 所以这里没有参考标准库的实现来处理不支持随机访问的数据容器
/// 直接使用使用for循环 + 下标访问实现向量运算
///
/// 本文件的运算函数大多在固定尺寸类型（VectorN、MatrixMN）的热路径上，
/// 下面几条是实测得出的取舍：
/// 1. 累加不从 0 开始。严格浮点语义下 `sum = 0; sum += x;` 不能化简成 `sum = x;`，
///    每个输出分量都会多进行一次加法，所以统一取第一个乘积作累加初值
/// 2. 用下标循环，不用范围 for 循环。固定尺寸类型的 size() 是编译期常量，下标循环会被完全展开
///    而 MSVC 对 begin()/end() 指针比较的范围 for 循环不会被展开
/// 3. 归一化用逐分量除法，不先求倒数再逐分量相乘：后者每个分量多一次舍入（约 1 ulp），
///    且部分整数计算 n * (1/n) 可能得到不精确的值（如 49.0 *(1/49.0) → 0.99999999999999989，而不是精确的 1）
namespace math{


A_ALWAYS_INLINE std::pair<double, double> twoSum(double a, double b) {
    double s = a + b;
    double t = s - a;
    double e = (a - (s - t)) + (b - t);
    return {s, e};
}

A_ALWAYS_INLINE double eps(double t)
{
    if (t == 0)
        //return pow(2.0, -1074.0);
        return pow(2.0, -1075.0);
    else
        //return pow(2.0, -52.0 + floor(log(fabs(t)) / log(2.0)));
        return pow(2.0, -53.0 + floor(log(fabs(t)) / log(2.0)));
}

// msvc has std::size for vc2015+
#if defined _MSC_VER || __cplusplus >= 201703L

using std::size;  // use std::size in stdlib

#else

template <typename Container>
A_ALWAYS_INLINE auto size(const Container& vec) noexcept
    -> decltype(vec.size())
{
    return vec.size();
}

template <class _Scalar, size_t N>
constexpr size_t size(const _Scalar (&)[N]) noexcept
{
    return N;
}
#endif


/// sign

template<typename _Scalar>
A_ALWAYS_INLINE int sign(_Scalar val)
{
    if(val > 0)
        return 1;
    else if(val < 0)
        return -1;
    return 0;
}

template<typename T>
A_ALWAYS_INLINE 
typename std::enable_if<std::is_arithmetic<T>::value, T>::type
rem(T x, T y)
{
    return x - int(x / y) * y;
}


template<typename T>
A_ALWAYS_INLINE typename std::enable_if<std::is_floating_point<T>::value, T>::type
mod(T x, T y)
{
    if (y == 0) return x;
    return x - floor(x / y) * y;
}


template<typename T>
A_ALWAYS_INLINE
typename std::enable_if<std::is_arithmetic<T>::value, T>::type
fix(T x)
{
    return (int)x;
}


/// cot acot

A_ALWAYS_INLINE double cot(double a)
{
    return cos(a) / sin(a);
};

A_ALWAYS_INLINE double acot(double a)
{
    return atan(1 / a);
}

/// dot

template<typename Container1, typename Container2>
A_ALWAYS_INLINE double dot(const Container1& vec1, const Container2& vec2)
{
    assert (size(vec1) == size(vec2));
    assert (size(vec1) > 0);
    size_t s = size(vec2);
    double retval = vec1[0] * vec2[0];
    for (size_t i = 1; i < s; i++)
    {
        retval += vec1[i] * vec2[i];
    }
    return retval;
}


template<size_t N1, size_t N2>
A_ALWAYS_INLINE double dot(const double(&vec1)[N1], const double(&vec2)[N2])
{
    static_assert(N1 == N2, "dot product requires two vectors of the same size");
    double retval = vec1[0] * vec2[0];
    for (size_t i = 1; i < N1; i++)
    {
        retval += vec1[i] * vec2[i];
    }
    return retval;
}


A_ALWAYS_INLINE double dot(const double* vec1, const double* vec2, size_t N)
{
    assert (N > 0);
    double retval = vec1[0] * vec2[0];
    for (size_t i = 1; i < N; i++)
    {
        retval += vec1[i] * vec2[i];
    }
    return retval;
}

A_ALWAYS_INLINE double dot3(const double* vec1, const double* vec2)
{
    return dot(vec1, vec2, 3);
}


/// cross

template<typename Vector3D1, typename Vector3D2>
A_ALWAYS_INLINE auto cross(const Vector3D1& vec1, const Vector3D2& vec2)
    -> typename std::enable_if<!std::is_pointer<Vector3D1>::value && !std::is_pointer<Vector3D2>::value, Vector3D1>::type
{
    assert (size(vec1) >= 3 && size(vec2) >= 3);

    return Vector3D1{
        vec1[1] * vec2[2] - vec1[2] * vec2[1],
        vec1[2] * vec2[0] - vec1[0] * vec2[2],
        vec1[0] * vec2[1] - vec1[1] * vec2[0]
    };
}

A_ALWAYS_INLINE void cross(double* res, const double* vec1, const double* vec2)
{
    res[0] = vec1[1] * vec2[2] - vec1[2] * vec2[1];
    res[1] = vec1[2] * vec2[0] - vec1[0] * vec2[2];
    res[2] = vec1[0] * vec2[1] - vec1[1] * vec2[0];
}




template<size_t N1, size_t N2>
A_ALWAYS_INLINE std::array<double, 3> cross(const double (&vec1)[N1], const double (&vec2)[N2])
{
    static_assert(N1 >= 3, "cross product requires vectors of at least size 3");
    static_assert(N2 >= 3, "cross product requires vectors of at least size 3");
    
    return std::array<double, 3>{
        vec1[1] * vec2[2] - vec1[2] * vec2[1],
        vec1[2] * vec2[0] - vec1[0] * vec2[2],
        vec1[0] * vec2[1] - vec1[1] * vec2[0]
    };
}


A_ALWAYS_INLINE std::array<double, 3> cross3(const double* vec1, const double* vec2)
{
    return std::array<double, 3>{
        vec1[1] * vec2[2] - vec1[2] * vec2[1],
        vec1[2] * vec2[0] - vec1[0] * vec2[2],
        vec1[0] * vec2[1] - vec1[1] * vec2[0]
    };
}

/// squaredNorm

A_ALWAYS_INLINE double squaredNorm(const double* vec, size_t N)
{
    assert (N > 0);
    double sumsq = vec[0] * vec[0];
    for (size_t i = 1; i < N; i++)
    {
        sumsq += vec[i] * vec[i];
    }
    return sumsq;
}


/// @note 这里用下标循环而不是范围 for：
//        固定尺寸类型（VectorN、std::array）的 size() 是常量，下标循环会被完全展开
//        而 MSVC 对 begin()/end() 指针比较的范围 for 循环不会被展开
template<typename Vector>
A_ALWAYS_INLINE auto squaredNorm(const Vector& vec)
    -> typename std::enable_if<!std::is_pointer<Vector>::value, double>::type
{
    assert (size(vec) > 0);
    const size_t s = size(vec);
    double sumsq = vec[0] * vec[0];
    for (size_t i = 1; i < s; i++) {
        sumsq += vec[i] * vec[i];
    }
    return sumsq;
}

template <size_t N>
A_ALWAYS_INLINE double squaredNorm(const double (&vec)[N])
{
    double sumsq = vec[0] * vec[0];
    for (size_t i = 1; i < N; i++)
    {
        sumsq += vec[i] * vec[i];
    }
    return sumsq;
}


/// norm

A_ALWAYS_INLINE double norm(const double* vec, size_t N)
{
    return sqrt(squaredNorm(vec, N));
}


template<typename Vector>
A_ALWAYS_INLINE auto norm(const Vector& vec)
    -> typename std::enable_if<!std::is_pointer<Vector>::value, double>::type
{
    return sqrt(squaredNorm(vec));
}



template <size_t N>
A_ALWAYS_INLINE double norm(const double (&vec)[N])
{
    return sqrt(squaredNorm(vec));
}


/// normalize
A_ALWAYS_INLINE double normalize(double* vec, size_t N)
{
    double mag = norm(vec, N);
    if (A_LIKELY(mag != 0)){
        for (size_t i = 0; i < N; i++)
        {
            vec[i] /= mag;
        }
    }
    return mag;
}


/// @note 用下标循环，范围 for 在固定尺寸类型上不会被完全展开
template<typename Vector>
A_ALWAYS_INLINE auto normalize(Vector& vec)
-> typename std::enable_if<!std::is_pointer<Vector>::value, double>::type
{
    double mag = norm(vec);
    if (A_LIKELY(mag != 0)){
        typedef typename std::decay<decltype(vec[0])>::type Element;
        const size_t s = size(vec);
        for (size_t i = 0; i < s; i++) {
            vec[i] = static_cast<Element>(vec[i] / mag);
        }
    }
    return mag;
}



template <size_t N>
A_ALWAYS_INLINE double normalize(double (&vec)[N])
{
    double mag = norm(vec);
    if (A_LIKELY(mag != 0)){
        for (size_t i = 0; i < N; i++)
        {
            vec[i] /= mag;
        }
    }
    return mag;
}


/// normalized


template<typename Vector>
A_ALWAYS_INLINE auto normalized(const Vector& vec)
-> typename std::enable_if<!std::is_pointer<Vector>::value, Vector>::type
{
    Vector retval{ vec };
    normalize(retval);
    return retval;
}



template <size_t N>
A_ALWAYS_INLINE std::array<double, N> normalized(double (&vec)[N])
{
    std::array<double, N> retval;
    double mag = norm(vec);
    if (A_LIKELY(mag != 0)){
        for (size_t i = 0; i < N; i++)
        {
            retval[i] = vec[i] / mag;
        }
    }
    else {
        for (size_t i = 0; i < N; i++) {
            retval[i] = vec[i];
        }
    }
    return retval;
}

template <size_t N>
A_ALWAYS_INLINE std::array<double, N> normalized(const double* vec)
{
    std::array<double, N> retval;
    double mag = norm(vec, N);
    if (A_LIKELY(mag != 0)){
        for (size_t i = 0; i < N; i++)
        {
            retval[i] = vec[i] / mag;
        }
    }
    else {
        for (size_t i = 0; i < N; i++) {
            retval[i] = vec[i];
        }
    }
    return retval;
}

/// @brief 判断类型是否为向量运算可用的数值类型
template<typename T>
struct is_arithmetic_element : std::integral_constant<bool,
    std::is_arithmetic<T>::value
    && !std::is_same<T, char>::value
    && !std::is_same<T, wchar_t>::value
    && !std::is_same<T, char16_t>::value
    && !std::is_same<T, char32_t>::value>
{};


/// @brief  仅当 T 为向量运算可用的数值类型时该重载才存在
/// @note   
/// 老版本 MSVC（VS2015）解析不了嵌套在 decltype 里的类模板，会误报 C2955
/// 故用该函数模板判断元素类型，而不是写在 decltype 内部，只声明不定义，仅用于 SFINAE 探测
template<typename T>
typename std::enable_if<is_arithmetic_element<T>::value, std::true_type>::type
arithmeticElementCheck(T);


// 定义向量特征：必须要有 size() 和数值型元素的 operator[]，
// 且元素为可写左值，支持 += 和 -=
template<typename T>
struct is_vector_like {
private:
    template<typename U>
    static auto test(int) -> decltype(
        sizeof(std::declval<U>()[0]),                           // 有 operator[] (用 sizeof 取用返回值避免报 unused-result)
        size(std::declval<U>()),                                // 有 size() 函数
        sizeof(std::declval<U&>()[0] += std::declval<U>()[0]),  // 元素支持 +=
        sizeof(std::declval<U&>()[0] -= std::declval<U>()[0]),  // 元素支持 -=
        arithmeticElementCheck(std::declval<U>()[0])            // 元素类型为数值类型（置于末尾，使推导结果为 std::true_type）
    );
    
    template<typename>
    static std::false_type test(...);
    
public:
    static constexpr bool value = decltype(test<T>(0))::value;
};

/// @brief Eigen 矩阵类型：只有向量（行数或列数为 1）才参与按元素运算
/// @details 2 维矩阵不支持 operator[]，且自带矩阵运算符，不参与 math 命名空间的按元素运算
template<typename Scalar, int Rows, int Cols, int Options, int MaxRows, int MaxCols>
struct is_vector_like<::Eigen::Matrix<Scalar, Rows, Cols, Options, MaxRows, MaxCols>>
    : std::integral_constant<bool, Rows == 1 || Cols == 1> {};


/// + - * /

#define _AST_DEF_OP_SV(OP)                                                   \
template<typename Scalar, typename Vector>                                   \
A_ALWAYS_INLINE auto operator OP(Scalar scalar, const Vector& vec)                    \
-> typename std::enable_if<std::is_arithmetic<Scalar>::value && is_vector_like<Vector>::value, Vector>::type  \
{                                                                            \
    Vector retval{ vec };                                                    \
    size_t s = size(vec);                                                    \
    for (size_t i = 0; i < s; i++)                                           \
    {                                                                        \
        retval[i] OP##= scalar;                                              \
    }                                                                        \
    return retval;                                                           \
}


#define _AST_DEF_OP_VS(OP)                                                   \
template<typename Vector, typename Scalar>                                   \
A_ALWAYS_INLINE auto operator OP(const Vector& vec, Scalar scalar)                    \
-> typename std::enable_if<std::is_arithmetic<Scalar>::value && is_vector_like<Vector>::value, Vector>::type  \
{                                                                            \
    Vector retval{ vec };                                                    \
    size_t s = size(vec);                                                    \
    for (size_t i = 0; i < s; i++)                                           \
    {                                                                        \
        retval[i] OP##= scalar;                                              \
    }                                                                        \
    return retval;                                                           \
} 


#define _AST_DEF_OP_VV(OP)                                          \
template<typename Vector1, typename Vector2>                        \
A_ALWAYS_INLINE auto operator OP(const Vector1& vec1, const Vector2& vec2)\
-> typename std::enable_if<is_vector_like<Vector1>::value && is_vector_like<Vector2>::value, Vector1>::type  \
{                                                                   \
    assert(size(vec1) == size(vec2));                               \
    Vector1 retval{ vec1 };                                         \
    size_t s = size(vec1);                                          \
    for (size_t i = 0; i < s; i++)                                  \
    {                                                               \
        retval[i] OP##= vec2[i];                                    \
    }                                                               \
    return retval;                                                  \
}


#define _AST_DEF_OP(OP) \
_AST_DEF_OP_SV(OP)      \
_AST_DEF_OP_VS(OP)      \
_AST_DEF_OP_VV(OP)      \



_AST_DEF_OP(+)
_AST_DEF_OP(-)


_AST_DEF_OP_SV(*)
_AST_DEF_OP_SV(/)

_AST_DEF_OP_VS(*)
_AST_DEF_OP_VS(/)

// 乘除运算对于向量不应该是按元素运算，不启用以避免歧义
// _AST_DEF_OP_VV(*) 
// _AST_DEF_OP_VV(/) 




#if 0
/// @fixme: 这个模板无法起作用，受限于c++语言机制，无法为原生数组类型直接定义运算符重载
template<size_t N1, size_t N2>
A_ALWAYS_INLINE std::array<double, N1> operator+(const double (&vec1)[N1], const double (&vec2)[N2])
{
    static_assert(N1 == N2, "plus operator requires vectors of the same dimension");
    std::array<double, N1> retval{};
    for (size_t i = 0; i < N1; i++)
    {
        retval[i] = vec1[i] + vec2[i];
    }
    return retval;
}
#endif


/// 矩阵乘法


template<typename _Scalar, size_t I, size_t J, size_t K>
A_ALWAYS_INLINE std::array<std::array<_Scalar, K>, I> mtimes(
    const _Scalar(&left)[I][J],
    const _Scalar(&right)[J][K]
)
{
    std::array<std::array<_Scalar, K>, I> retval;
    for (size_t i = 0; i < I; i++)
    {
        for (size_t k = 0; k < K ; k++) {
            _Scalar value = left[i][0] * right[0][k];
            for (size_t j = 1; j < J; j++)
            {
                value += left[i][j] * right[j][k];
            }
            retval[i][k] = value;
        }
    }
    return retval;
}

}

#define _ASTMATH _AST math::

#ifdef AST_BUILD_LIB  // 防止与其他库使用时出现冲突，默认只在编译时使用，否则需要主动开启
using namespace math;
#endif


/// @brief 矩阵乘法
/// @note 固定尺寸的小矩阵运算处在姿态、坐标变换等热路径上，
///       用 A_ALWAYS_INLINE 强制内联，避免每次乘法都付出一次函数调用和结果回拷的开销
template<typename _Scalar, size_t I, size_t J, size_t K>
A_ALWAYS_INLINE MatrixMN<_Scalar, I, K> operator* (
    const MatrixMN<_Scalar, I, J>& left,
    const MatrixMN<_Scalar, J, K>& right
)
{
    MatrixMN<_Scalar, I, K> retval;
    for (size_t i = 0; i < I; i++)
    {
        for (size_t k = 0; k < K; k++) {
            _Scalar value = left(i, 0) * right(0, k);
            for (size_t j = 1; j < J; j++)
            {
                value += left(i, j) * right(j, k);
            }
            retval(i, k) = value;
        }
    }
    return retval;
}

/// @brief 3×3 矩阵乘法
/// @note 
/// 只对浮点标量启用
/// 整型的乘积会提升到 int，聚合初始化里的窄化转换在 Clang 上会报错（-Wc++11-narrowing），在 GCC 上为警告（-Wnarrowing）
/// 而且整型逐元素截断的时机与通用循环不同。整型矩阵继续走上面的通用三重循环。
template<typename _Scalar>
A_ALWAYS_INLINE typename std::enable_if<std::is_floating_point<_Scalar>::value,
                                        MatrixMN<_Scalar, 3, 3>>::type
operator* (
    const MatrixMN<_Scalar, 3, 3>& left,
    const MatrixMN<_Scalar, 3, 3>& right
)
{
    const _Scalar l00 = left(0, 0), l01 = left(0, 1), l02 = left(0, 2);
    const _Scalar l10 = left(1, 0), l11 = left(1, 1), l12 = left(1, 2);
    const _Scalar l20 = left(2, 0), l21 = left(2, 1), l22 = left(2, 2);
    const _Scalar r00 = right(0, 0), r01 = right(0, 1), r02 = right(0, 2);
    const _Scalar r10 = right(1, 0), r11 = right(1, 1), r12 = right(1, 2);
    const _Scalar r20 = right(2, 0), r21 = right(2, 1), r22 = right(2, 2);
    return MatrixMN<_Scalar, 3, 3>{{
        {l00 * r00 + l01 * r10 + l02 * r20, l00 * r01 + l01 * r11 + l02 * r21, l00 * r02 + l01 * r12 + l02 * r22},
        {l10 * r00 + l11 * r10 + l12 * r20, l10 * r01 + l11 * r11 + l12 * r21, l10 * r02 + l11 * r12 + l12 * r22},
        {l20 * r00 + l21 * r10 + l22 * r20, l20 * r01 + l21 * r11 + l22 * r21, l20 * r02 + l21 * r12 + l22 * r22},
    }};
}

/// @brief 矩阵乘向量
/// @note 每个分量取第一个乘积作初值，省掉一次加 0
template<typename _Scalar, size_t I, size_t J>
A_ALWAYS_INLINE VectorN<_Scalar, I> operator*(
    const MatrixMN<_Scalar, I, J>& left,
    const VectorN<_Scalar, J>& right
)
{
    VectorN<_Scalar, I> result;
    for (size_t i = 0; i < I; ++i) {
        _Scalar sum = left(i, 0) * right[0];
        for (size_t j = 1; j < J; ++j) {
            sum += left(i, j) * right[j];
        }
        result[i] = sum;
    }
    return result;
}

/// @brief 向量乘矩阵
/// @note 每个分量取第一个乘积作初值，省掉一次加 0；先按 j 铺一遍再按 i 累加
template<typename _Scalar, size_t I, size_t J>
A_ALWAYS_INLINE VectorN<_Scalar, J> operator*(
    const VectorN<_Scalar, I>& left,
    const MatrixMN<_Scalar, I, J>& right
)
{
    VectorN<_Scalar, J> result;
    for (size_t j = 0; j < J; ++j) {
        result[j] = left[0] * right(0, j);
    }
    for (size_t i = 1; i < I; ++i) {
        for (size_t j = 0; j < J; ++j) {
            result[j] += left[i] * right(i, j);
        }
    }
    return result;
}

/// @brief 转置矩阵乘向量
template<typename _Scalar, size_t I, size_t J>
A_ALWAYS_INLINE VectorN<_Scalar, J> operator*(const TransposeMatrix<MatrixMN<_Scalar, I, J>>& left, const VectorN<_Scalar, I>& right)
{
    return right * left.operand();
}

/// @brief 矩阵乘转置矩阵
template<typename _Scalar, size_t I, size_t J, size_t K>
A_ALWAYS_INLINE MatrixMN<_Scalar, I, K> operator*(const MatrixMN<_Scalar, I, J>& left, const TransposeMatrix<MatrixMN<_Scalar, K, J>>& right)
{
    return left * right.eval();
}

/// @brief 转置矩阵乘矩阵
template<typename _Scalar, size_t I, size_t J, size_t K>
A_ALWAYS_INLINE MatrixMN<_Scalar, J, K> operator*(const TransposeMatrix<MatrixMN<_Scalar, I, J>>& left, const MatrixMN<_Scalar, I, K>& right)
{
    return left.eval() * right;
}

/// @brief 转置矩阵乘转置矩阵
template<typename _Scalar, size_t I, size_t J, size_t K>
A_ALWAYS_INLINE MatrixMN<_Scalar, J, K> operator*(const TransposeMatrix<MatrixMN<_Scalar, I, J>>& left, const TransposeMatrix<MatrixMN<_Scalar, K, I>>& right)
{
    return left.eval() * right.eval();
}




/*! @} */

AST_NAMESPACE_END
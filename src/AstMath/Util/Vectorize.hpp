///
/// @file      Vectorize.hpp
/// @brief     向量化指令集
/// @details   提供以下宏定义：
///            - A_VECTORIZE_*：  反映编译器实际启用的指令集，与工程配置无关；
///            - AST_VECTORIZE_*：在启用 AST_USE_VECTORIZE 时定义，映射到 A_VECTORIZE_*
///            需要使用向量化指令集的模块应自行 include 本头文件，
///            本头文件会自动包含所启用的向量化指令集对应的内部函数声明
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

#pragma once

#include "AstGlobal.h"

AST_NAMESPACE_BEGIN

/*!
    @addtogroup 
    @{
*/

/// @name 编译器能力（只反映编译器的指令集开关，与工程配置无关）
/// @{

#if defined(__AVX2__)
#   define A_VECTORIZE_AVX2 1
#endif

// AVX2 必然包含 AVX，某些编译器只给 __AVX2__ 时也补上 __AVX__ 层
#if defined(__AVX__) || defined(A_VECTORIZE_AVX2)
#   define A_VECTORIZE_AVX 1
#endif

// x64 平台天然支持 SSE2，但 MSVC 不定义 __SSE2__
#if defined(__SSE2__) || defined(_M_X64) || defined(_M_AMD64) || (defined(_M_IX86_FP) && _M_IX86_FP >= 2)
#   define A_VECTORIZE_SSE2 1
#endif

// GCC/Clang 由 -mfma 定义 __FMA__；MSVC 没有对应宏，按 AVX2 判定（AVX2 机器必有 FMA3）
#if defined(__FMA__) || (defined(_MSC_VER) && defined(A_VECTORIZE_AVX2))
#   define A_VECTORIZE_FMA 1
#endif

/// @}

/// @name 工程配置（AST_USE_VECTORIZE 打开时，把编译器能力映射成 AST_VECTORIZE_*）
/// @note 这些宏按编译单元生效：只有 include 了本头文件、且编译时启用了对应指令集的编译单元才会看到它。
///       使用向量化代码的模块应当自己 include 本头文件。
/// @{

#if defined(AST_USE_VECTORIZE)
#   ifdef A_VECTORIZE_AVX2
#       define AST_VECTORIZE_AVX2 A_VECTORIZE_AVX2
#   endif
#   ifdef A_VECTORIZE_AVX
#       define AST_VECTORIZE_AVX A_VECTORIZE_AVX
#   endif
#   ifdef A_VECTORIZE_SSE2
#       define AST_VECTORIZE_SSE2 A_VECTORIZE_SSE2
#   endif
#   ifdef A_VECTORIZE_FMA
#       define AST_VECTORIZE_FMA A_VECTORIZE_FMA
#   endif
#else
#   undef AST_VECTORIZE_AVX2
#   undef AST_VECTORIZE_AVX
#   undef AST_VECTORIZE_SSE2
#   undef AST_VECTORIZE_FMA
#endif

/// @}

/*! @} */

AST_NAMESPACE_END

/// 根据 AST_VECTORIZE_* 宏定义，在全局作用域引入对应的内部函数声明
#if defined(AST_VECTORIZE_AVX)
#   include <immintrin.h>
#elif defined(AST_VECTORIZE_SSE2)
#   include <emmintrin.h>
#endif


///
/// @file      MatrixView.hpp
/// @brief
/// @details
/// @author    axel
/// @date      2026-12-29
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

template <typename T>
class MatrixView
{
public:
    MatrixView() = default;
    ~MatrixView() = default;
public:
    T operator[](size_t index) const { return data_[index]; }
    T& operator[](size_t index) { return data_[index]; }
    T operator()(size_t row, size_t col) const { return data_[row * col_ + col]; }
    T& operator()(size_t row, size_t col) { return data_[row * col_ + col]; }
    T* data() { return data_; }
    size_t size() const { return row_ * col_; }
    size_t row() const { return row_; }
    size_t col() const { return col_; }
    bool empty() const { return row_ == 0 || col_ == 0; }
public:
    T* data_{};
    size_t row_{};
    size_t col_{};
};

/*! @} */

AST_NAMESPACE_END

///
/// @file      VectorView.hpp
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
#include <type_traits>
#include <vector>

AST_NAMESPACE_BEGIN

/*!
    @addtogroup 
    @{
*/


template <typename T>
class VectorView
{
public:
    VectorView() = default;
    ~VectorView() = default;
    VectorView(T* data, size_t size) : data_(data), size_(size) {}

    template <typename U, typename std::enable_if<std::is_convertible<U*, T*>::value, int>::type = 0>
    VectorView(std::vector<U>& vec) : data_(vec.data()), size_(vec.size()) {}

    template <typename U, typename std::enable_if<std::is_convertible<const U*, T*>::value, int>::type = 0>
    VectorView(const std::vector<U>& vec) : data_(vec.data()), size_(vec.size()) {}
public:
    T operator[](size_t index) const { return data_[index]; }
    T& operator[](size_t index) { return data_[index]; }
    T* data() { return data_; }
    size_t size() const { return size_; }
    bool empty() const { return size_ == 0; }
    T* begin() const { return data_; }
    T* end() const { return data_ + size_; }
    void setConstant(T value) { for (size_t i = 0; i < size_; ++i) data_[i] = value; }
    void setZero() { setConstant(0.0); }
    void setOnes() { setConstant(1.0); }
public:
    T* data_{};
    size_t size_{};
};


/*! @} */

AST_NAMESPACE_END

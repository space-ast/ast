///
/// @file      Win32.hpp
/// @brief     Windows 平台相关接口
/// @details   封装 Win32 API，提升使用便捷性
/// @author    axel
/// @date      2026-12-06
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
#include "AstUtil/Any.hpp"
#include "AstUtil/StringView.hpp"

AST_NAMESPACE_BEGIN

/*!
    @addtogroup Platform
    @{
*/

#if defined(_WIN32) || defined(AST_PARSED_BY_DOXYGEN)

/// @brief 读取注册表值
/// @details 键路径格式为 "<根键>\\<子键>"，例如
///          "HKEY_CURRENT_USER\\Software\\SpaceAST\\Settings"。
///          根键支持长名和短名：
///          HKEY_CLASSES_ROOT / HKCR、HKEY_CURRENT_USER / HKCU、
///          HKEY_LOCAL_MACHINE / HKLM、HKEY_USERS / HKU、HKEY_CURRENT_CONFIG / HKCC；
///          子键只用 '\' 分隔，首尾多余的 '\' 会被忽略；'/' 是合法的键名字符，不会被当作分隔符。
///          路径与值名均按 UTF-8 解释。
///
///          输出值的类型由注册表值类型决定：
///          | 注册表类型    | Any 中持有的类型            |
///          | ------------- | --------------------------- |
///          | REG_SZ        | std::string                 |
///          | REG_EXPAND_SZ | std::string（环境变量已展开）|
///          | REG_MULTI_SZ  | std::vector<std::string>    |
///          | REG_DWORD     | uint32_t                    |
///          | REG_QWORD     | uint64_t                    |
///          | REG_BINARY    | std::vector<uint8_t>        |
///
///          字符串值的终止符：REG_SZ / REG_EXPAND_SZ 只去掉结尾的 NUL，
///          数据中间出现的 NUL 及其后的字节原样保留（因此返回的 std::string 里可能含内嵌 NUL）；
///          REG_EXPAND_SZ 的 %VAR% 在每段（以 NUL 分隔）内分别展开。
///          REG_MULTI_SZ 以空串作为列表结束，其后的字节不属于该值。
///
/// @param key       注册表键路径（UTF-8），例如 "HKCU\\Software\\SpaceAST"
/// @param valueName 值名称（UTF-8）；为空表示该键的默认值
/// @param value     输出参数，成功时写入读到的值，失败时保持不变
/// @return 错误码
/// @note 读取的视图与调用进程的位数一致：32 位进程在 64 位系统上读取 HKLM\\Software 等位置时会被 WOW64 重定向到 Wow6432Node。
/// @warning 仅在 Windows 平台上实现
A_NODISCARD AST_UTIL_API errc_t aGetRegistryValue(StringView key, StringView valueName, Any& value);

/// @brief 读取注册表值，失败时返回空 Any
/// @details 参数含义与带出参的重载相同，只是把"是否成功"压缩成了一个空 Any。
/// @param key       注册表键路径（UTF-8）
/// @param valueName 值名称（UTF-8）；为空表示该键的默认值
/// @return 读到的值；失败时返回空 Any
/// @warning 无法区分"值不存在"与"读取失败"，需要区分时请用带出参的重载
/// @warning 仅在 Windows 平台上实现
A_NODISCARD AST_UTIL_API Any aGetRegistryValue(StringView key, StringView valueName);

#endif

/*! @} */

AST_NAMESPACE_END

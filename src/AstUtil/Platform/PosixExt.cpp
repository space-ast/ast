///
/// @file      PosixExt.cpp
/// @brief     
/// @details   
/// @author    axel
/// @date      2026-02-19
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

#include "PosixExt.hpp"
#include "Posix.hpp"
#include <cstdarg>
#include <cstdio>

AST_NAMESPACE_BEGIN

#if defined(_WIN32)
extern _locale_t _ast_locale_ensure();
#endif

int posix::vscprintf(const char *format, va_list args)
{
#if defined(_WIN32)
    return _vscprintf_l(format, _ast_locale_ensure(), args);
#else
    return posix::vsnprintf(nullptr, 0, format, args);
#endif
}



std::string posix::strformat(const char *format, ...)
{
    va_list args;
    va_start(args, format);
    std::string str = posix::vstrformat(format, args);
    va_end(args);
    return str;
}

std::string posix::vstrformat(const char *format, va_list args)
{
    va_list args2;
    va_copy(args2, args);
    int len = posix::vscprintf(format, args2);
    va_end(args2);
    if (len <= 0)
        return std::string();
    size_t size = static_cast<size_t>(len) + 1;
    std::string str(size, '\0');
    int written = posix::vsnprintf(&str[0], size, format, args);
    if (written < 0)
        return std::string();
    str.resize(written);
    return str;
}

AST_NAMESPACE_END

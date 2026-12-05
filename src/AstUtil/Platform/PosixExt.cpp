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
#if defined(_WIN32)
#include <windows.h>                    // for HANDLE
#endif

AST_NAMESPACE_BEGIN

#if defined(_WIN32)
// 定义在IO.cpp，用于控制台输出
extern _locale_t _ast_locale_ensure();
extern bool isConsole(FILE* stream, HANDLE& handle);
extern int writeConsole(HANDLE handle, StringView str);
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
    std::string str;
    posix::vstrformat(str, format, args);
    return str;
}

errc_t posix::strformat(std::string& result, const char *format, ...)
{
    va_list args;
    va_start(args, format);
    errc_t rc = posix::vstrformat(result, format, args);
    va_end(args);
    return rc;
}

errc_t posix::vstrformat(std::string& result, const char *format, va_list args)
{
    if (format == nullptr)
        return eErrorNullInput;

    // args 会被下面的 vsnprintf 消耗，故先复制一份用于计算所需长度
    va_list args2;
    va_copy(args2, args);
    int len = posix::vscprintf(format, args2);
    va_end(args2);

    // 负数表示格式化失败，0 表示结果为空字符串
    if (len <= 0)
    {
        if(len == 0) { result.clear(); return eNoError; }
        return eError;
    }

    std::string str(static_cast<size_t>(len) + 1, '\0');
    int written = posix::vsnprintf(&str[0], str.size(), format, args);

    // posix::vsnprintf 按C99语义返回所需长度，输出被截断时该值不小于缓冲区大小，
    // 截断意味着缓冲区内容不完整，不能当作成功结果交给调用方
    if (written < 0 || static_cast<size_t>(written) >= str.size())
        return eError;

    str.resize(static_cast<size_t>(written));
    result.swap(str);
    return eNoError;
}

int posix::fputs(StringView str, FILE* stream)
{
#if defined(_WIN32)
    HANDLE handle;
    if (isConsole(stream, handle))
    {
        // 参见IO.cpp中vfprintf函数的注释
        return writeConsole(handle, str);
    }
#endif
    // 非控制台流按原样写出全部字节，不因内容中的'\0'提前结束
    size_t written = std::fwrite(str.data(), 1, str.size(), stream);
    return written == str.size() ? static_cast<int>(written) : -1;
}

AST_NAMESPACE_END

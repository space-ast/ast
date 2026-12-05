///
/// @file      IO.hpp
/// @brief     
/// @details   ~
/// @author    axel
/// @date      30.11.2025
/// @copyright 版权所有 (C) 2025-present, ast项目.
///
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
 
#pragma once
 
#include "AstGlobal.h"
#include "AstUtil/StringView.hpp"
#include <cwchar>       // for wchar_t, wprintf, ...
#include <cstdio>       // for std::fopen, std::printf, ...
#include <cstdarg>      // for va_list, va_start, va_end
#include <string>       // for std::string

// 只有当启用命名空间且定义了AST_ENABLE_OVERRIDE_STDLIB时，才覆盖标准库的函数
// 避免在极端情况下的名称冲突，例如using namespace std; using namespace ast; 虽然这不是推荐的做法

#if defined AST_BUILD_LIB && defined AST_ENABLE_NAMESPACE
#   ifndef AST_ENABLE_OVERRIDE_STDLIB  
#       define AST_ENABLE_OVERRIDE_STDLIB
#   endif // !AST_ENABLE_OVERRIDE_STDLIB
#endif



AST_NAMESPACE_BEGIN

/*!
    @addtogroup Platform
    @{
*/


namespace posix{

using std::FILE;

#ifdef _WIN32

/// @brief 打开文件
/// @param filepath 文件路径，utf-8编码
/// @param mode 文件打开模式
/// @return 文件指针
AST_UTIL_API
std::FILE* fopen(const char* filepath, const char* mode);


/// @brief 重新打开文件
/// @param filepath 文件路径，utf-8编码
/// @param mode 文件打开模式
/// @param stream 文件指针
/// @return 文件指针
AST_UTIL_API
FILE* freopen(const char* filepath, const char* mode, FILE* stream);


/// @brief 格式化输出
/// @param format 格式化字符串，utf-8编码
/// @param args 可变参数列表
/// @return 输出字符数
AST_UTIL_API
int vprintf(const char* format, va_list args);

/// @brief 格式化输出
/// @param stream 文件指针
/// @param format 格式化字符串，utf-8编码
/// @param args 可变参数列表
/// @return 输出字符数
AST_UTIL_API
int vfprintf(FILE* stream, const char* format, va_list args);

/// @brief 格式化输出
/// @param buffer 缓冲区指针，size不为0时不能为空
/// @param size 缓冲区大小（字节）
/// @param format 格式化字符串，utf-8编码
/// @param args 可变参数列表
/// @return 格式化后的字符数（不含终止符），语义同C99的std::vsnprintf
AST_UTIL_API 
int vsnprintf(char* buffer, size_t size, const char* format, va_list args);

/// @brief 格式化输出
/// @param buffer 缓冲区指针，size不为0时不能为空
/// @param size 缓冲区大小（字节）
/// @param format 格式化字符串，utf-8编码
/// @param ... 可变参数
/// @return 格式化后的字符数（不含终止符），语义同C99的std::snprintf
AST_UTIL_API
int snprintf(char* buffer, size_t size, const char* format, ...);

/// @brief 格式化输出
/// @param format 格式化字符串，utf-8编码
/// @param ... 可变参数
/// @return 输出字符数
AST_UTIL_API
int printf(const char* format, ...);

/// @brief 格式化输出
/// @param stream 文件指针
/// @param format 格式化字符串，utf-8编码
/// @param ... 可变参数
/// @return 输出字符数
AST_UTIL_API
int fprintf(FILE* stream, const char* format, ...);


/// @brief 格式化输出
/// @param format 格式化字符串，utf-8编码
/// @param ... 可变参数
/// @return 输出字符数
AST_UTIL_API
int wprintf(const wchar_t* format, ...);

/// @brief 格式化输出
/// @param stream 文件指针
/// @param format 格式化字符串，utf-8编码
/// @param ... 可变参数
/// @return 输出字符数
AST_UTIL_API
int fwprintf(FILE* stream, const wchar_t* format, ...);


/// @brief 写入字符串到文件流
/// @param s 字符串指针
/// @param stream 文件指针
/// @return 输出字符数
AST_UTIL_API
int fputs(const char *s, FILE *stream);


/// @brief 从控制台/文件流读取一个宽字符
/// @param stream 文件指针
/// @return 读取到的宽字符；文件结束或编码错误时返回 WEOF，编码错误时 errno 为 EILSEQ
/// @see fgets
AST_UTIL_API
wint_t fgetwc(FILE *stream);


/// @brief 从控制台/文件流读取一行
/// @details 如果是控制台流，则读入 UTF-8 编码的字节串；非控制台流则与标准库 fgets 一致
/// @param buf 缓冲区指针
/// @param size 缓冲区大小（字节）
/// @param stream 文件指针
/// @return 成功时返回 buf；失败或未读到任何字符即遇到文件结束返回 nullptr，
///         编码错误时 errno 为 EILSEQ
/// @see fgetwc
AST_UTIL_API
char* fgets(char* buf, int size, FILE* stream);

#else
using std::fopen;
using std::freopen;
using std::vprintf;
using std::vfprintf;
using std::vsnprintf;
using std::snprintf;
using std::printf;
using std::fprintf;
using std::wprintf;
using std::fwprintf;
using std::fputs;
using std::fgetwc;
using std::fgets;

#endif
}


#ifdef AST_ENABLE_OVERRIDE_STDLIB       // 是否覆盖标准库的函数
using namespace posix;
#endif


/// @brief 解析URI(统一资源标识符)并返回其对应的本地文件路径
/// @details 支持三种输入：
///        - 普通文件路径：原样返回，不检查文件是否存在，
///          例如 "C:\\Users\\axel\\Desktop\\file.txt"；
///        - `file://` 本地文件URI：支持 percent 解码（%20 等）与 localhost 主机名，
///          例如 file:///path/to/file.txt ；
///        - `http://`、`https://` 远程资源：下载并缓存在缓存文件夹（见 aCacheDir）中，
///          同一URI只下载一次，多个进程间用文件锁协调。
/// @param[in] uri 文件URI，utf-8编码
/// @param[out] filepath 本地文件路径，utf-8编码；
/// @return 错误码
AST_UTIL_CAPI errc_t aUriFetch(StringView uri, std::string& filepath);


/// @brief 打开URI(统一资源标识符)对应的文件
/// 例如 https://example.com/file.txt 、file:///path/to/file.txt 等
/// 也支持传入普通文件路径，即与 `fopen` 函数相同，
/// 例如 "C:\\Users\\axel\\Desktop\\file.txt" 等
/// @details 内部先调用 aUriFetch 得到本地路径，再以 `mode` 打开。
///          远程资源会被下载并缓存，因此同一URI的第二次打开不会再联网。
///          打开远程二进制资源时建议使用 "rb"。
/// @param[in] uri 文件URI，utf-8编码
/// @param[in] mode 文件打开模式，网络文件只支持 "r"、"rb"
/// @return 文件指针，失败时返回空指针并设置 errno
AST_UTIL_CAPI std::FILE* uriopen(const char* uri, const char* mode);


A_ALWAYS_INLINE 
std::FILE* ast_fopen(const char* filepath, const char* mode)
{
    return posix::fopen(filepath, mode);
}


A_ALWAYS_INLINE
FILE* ast_freopen(const char* filepath, const char* mode, FILE* stream)
{
    return posix::freopen(filepath, mode, stream);
}



A_ALWAYS_INLINE 
int ast_vprintf(const char* format, va_list args)
{
    return posix::vprintf(format, args);
}


AST_UTIL_CAPI int ast_printf(const char* format, ...);


/// @brief 打印链接
/// @param text 链接文本
/// @param link 链接URL
/// @return 输出字符数
AST_UTIL_CAPI int aPrintLink(StringView text, StringView link);


/// @brief 获取文件当前行号
/// @param file 文件指针
/// @return 当前行号，从1开始计数
AST_UTIL_CAPI int aCurrentLineNumber(std::FILE* file);


/// @brief 获取文件路径
/// @param file 文件指针
/// @param filepath 输出文件路径，utf-8编码
/// @return 错误码
AST_UTIL_CAPI errc_t aGetFilePath(std::FILE* file, std::string& filepath);


/// @brief 获取文件路径
/// @param file 文件指针
/// @return 文件路径，utf-8编码
A_ALWAYS_INLINE std::string aGetFilePath(std::FILE* file)
{
    std::string filepath;
    errc_t rc = aGetFilePath(file, filepath);
    A_UNUSED(rc);
    return filepath;
}



/*! @} */



AST_NAMESPACE_END
 

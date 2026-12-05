/// @file      IO.cpp
/// @brief     
/// @details   ~
/// @author    axel
/// @date      30.11.2025
/// @copyright 版权所有 (C) 2025-present, ast项目.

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
 
#include "IO.hpp"
#include "AstUtil/Encode.hpp"
#include "AstUtil/FileLock.hpp"
#include "AstUtil/FileSystem.hpp"
#include "AstUtil/Path.hpp"
#include "AstUtil/Logger.hpp"
#include "AstUtil/Network.hpp"
#include "AstUtil/RunTime.hpp"
#include "AstUtil/StringUtil.hpp"
#include "AstUtil/ScopeExit.hpp"
#include "AstUtil/PosixExt.hpp" // for posix::vstrformat

#include <cerrno>               // for EINVAL, ENOENT, EIO
#include <clocale>              // for _create_locale, _free_locale
#include <cstdarg>              // for va_list, va_start, va_end
#include <cstdint>              // for uint64_t
#include <cstring>              // for strcmp
#include <ctime>                // for std::time, std::time_t
#include <memory>               // for std::unique_ptr
#include <type_traits>          // for std::remove_pointer

#ifdef _WIN32
#include <windows.h>            // for Windows API
#include <io.h>                 // for _get_osfhandle
#include <wchar.h>              // for _wfopen, _wfreopen, _vwprintf_l, _vwfprintf_l
#else
#include <limits.h>             // for PATH_MAX
#include <fcntl.h>              // for fcntl, F_GETPATH
#include <unistd.h>             // for fileno
#endif


AST_NAMESPACE_BEGIN
 
#ifdef _WIN32

_locale_t _ast_locale_ensure()
{
    return aUTF8Locale();
}

namespace {

bool isConsole(FILE * stream, HANDLE& handle)
{
    handle = (HANDLE)_get_osfhandle(_fileno(stream));
    DWORD mode;
    // GetConsoleMode 成功说明流连接的是控制台
    return (handle != INVALID_HANDLE_VALUE && GetConsoleMode(handle, &mode));
}

int writeConsole(HANDLE handle, StringView str)
{
    if(str.size() == 0)
        return 0;
    std::wstring wstr = aUtf8ToWide(str);
    size_t wlen = wstr.size();

    // WriteConsoleW 可能只写入部分字符，需循环写完剩余部分
    size_t offset = 0;
    while (offset < wlen) {
        DWORD written = 0;
        if (!WriteConsoleW(handle, wstr.data() + offset, static_cast<DWORD>(wlen - offset), &written, nullptr)
            || written == 0) {
            return -1;
        }
        offset += written;
    }
    return (int)str.size();
}

} // namespace 

std::FILE* posix::fopen(const char* filepath, const char* mode)
{
    // support utf8
    std::wstring wpath = aMakeWin32Path(filepath);
    std::wstring wmode;
    aUtf8ToWide(mode, wmode);
    #ifndef AST_USE_CRT_SAFE
    return ::_wfopen(wpath.c_str(), wmode.c_str());
    #else
    FILE* stream = nullptr;
    errno_t err = ::_wfopen_s(&stream, wpath.c_str(), wmode.c_str());
    if (err != 0) {
        return nullptr;
    }
    return stream;
    #endif
}


FILE *posix::freopen(const char *filepath, const char *mode, FILE *stream)
{
    std::wstring wpath = aMakeWin32Path(filepath);
    std::wstring wmode;
    aUtf8ToWide(mode, wmode);
    #ifndef AST_USE_CRT_SAFE
    return ::_wfreopen(wpath.c_str(), wmode.c_str(), stream);
    #else
    errno_t err = ::_wfreopen_s(&stream, wpath.c_str(), wmode.c_str(), stream);
    if (err != 0) {
        return nullptr;
    }
    return stream;
    #endif
}


int posix::vprintf(const char* format, va_list args)
{
    return posix::vfprintf(stdout, format, args);
}

int posix::vsnprintf(char * buffer, size_t size, const char * format, va_list args)
{
    auto locale = _ast_locale_ensure();

    // 与 C99 的 std::vsnprintf 一致：缓冲区为空时只查询所需长度
    if (buffer == nullptr || size == 0)
        return _vscprintf_l(format, locale, args);

    va_list args2;
    va_copy(args2, args);
    int written = _vsnprintf_l(buffer, size, format, locale, args2);
    va_end(args2);

    // _vsnprintf_l 是遗留接口，与 C99 有两处差异：
    // 1. 缓冲区不足时返回 -1，而不是所需长度；
    // 2. 缓冲区大小恰好等于输出长度（没有终止符的空间）时，它写满整个缓冲区
    //    却返回该长度表示成功，缓冲区未以 \0 终止。
    // 因此成功条件是 0 <= written < size
    // 仅判断 written >= 0 会漏掉第 2 种情况，返回一个未以 \0 终止的缓冲区。
    if (written >= 0 && static_cast<size_t>(written) < size)
    {
        return written;
    }

    // 缓冲区不足：以 \0 终止，并返回格式化完整字符串所需的长度
    int needed = _vscprintf_l(format, locale, args);
    buffer[size - 1] = '\0';
    return needed;
}

int posix::snprintf(char* buffer, size_t size, const char* format, ...)
{
    va_list args;
    va_start(args, format);
    int result = posix::vsnprintf(buffer, size, format, args);
    va_end(args);
    return result;
}

int posix::printf(const char* format, ...)
{
    va_list args;
    int result;
    va_start(args, format);
    result = posix::vprintf(format, args);
    va_end(args);
    return result;
}

int posix::vfprintf(FILE * stream, const char * format, va_list args)
{
    HANDLE handle;
    if (isConsole(stream, handle)) 
    {
        /*
            如果是控制台，则直接通过 WriteConsoleW 函数打印
            而不是通过 _vfprintf_l 函数打印输出
            
            原因：
            部分版本的 ucrt 的 _vfprintf_l 函数对 locale 参数的支持不完整，无法正确处理 UTF-8 编码的字符串
            实测 Windows SDK 10.0.18362.0 版本的 ucrt 有问题，Windows SDK 10.0.26100.0 版本的 ucrt 无问题
            具体可以参见 ucrt 源码的 lowio/write.cpp 的 _write_nolock 函数
            老版本的这个函数没有 __crt_cached_ptd_host& ptd 参数
        */

        // vstrformat 以错误码区分“格式化失败”和“结果为空”，
        // 失败时返回负值，与 C99 及非控制台分支的 _vfprintf_l 保持一致
        std::string str;
        if (posix::vstrformat(str, format, args) != eNoError)
            return -1;
        return writeConsole(handle, StringView(str));
    }
    auto locale = _ast_locale_ensure();
    return _vfprintf_l(stream, format, locale, args);
}

int posix::fprintf(FILE * stream, const char * format, ...)
{
    va_list args;
    int result;
    va_start(args, format);
    result = posix::vfprintf(stream, format, args);
    va_end(args);
    return result;
}

int posix::wprintf(const wchar_t * format, ...)
{
    va_list args;
    int result;
    va_start(args, format);
    result = _vwprintf_l(format, _ast_locale_ensure(), args);
    va_end(args);
    return result;
}

int posix::fwprintf(FILE * stream, const wchar_t * format, ...)
{
    va_list args;
    int result;
    va_start(args, format);
    result = _vfwprintf_l(stream, format, _ast_locale_ensure(), args);
    va_end(args);
    return result;
}

int posix::fputs(const char *s, FILE *stream)
{
    HANDLE handle;
    if (isConsole(stream, handle)) 
    {
        /* 参见 vfprintf 函数注释 */
        return writeConsole(handle, StringView(s));
    }
    return std::fputs(s, stream);
}


wint_t posix::fgetwc(FILE *stream)
{
    // 文件、管道等走函数末尾的标准库实现
    HANDLE h;
    if (isConsole(stream, h))
    {
        // 标准库 std::fgetwc 能否正常从控制台流读取宽字符依赖于 locale 和 ConsoleCP 的全局状态正确配置
        // 即必须 setlocale(LC_ALL, "") 且将 ConsoleCP 设置为 ACP
        // 否则会导致读取到错误编码的宽字符
        // 
        // 这里封装了相关逻辑，在调用该函数前不需要进行前置的 locale 设置和 ConsoleCP 的设置，
        // 直接调用 posix::fgetwc 即可读取到正确的宽字符

        UINT originalCP = ::GetConsoleCP();
        UINT acp = ::GetACP();
        auto guard = aScopeExit([originalCP](){
            ::SetConsoleCP(originalCP);     // 离开作用域（含提前 return）时恢复
        });
        if(originalCP != acp)
        {
            if(!::SetConsoleCP(acp))
            {
                // 代码页切不过去就无法保证字节编码与 ANSI locale 一致，按编码错误处理
                DWORD err = ::GetLastError();
                aWarning("SetConsoleCP failed, err: %d", err);
                guard.release();            // 代码页未变，无需恢复
                errno = EILSEQ;
                return WEOF;
            }
        }
        else
        {
            guard.release();                // 本来就是这个代码页，无需恢复
        }

        // if(::GetConsoleCP() == ::GetACP())
        {
            if (acp == CP_UTF8)
            {
                // 单独处理 UTF-8 编码的多字节字符
                char mbc[4]{};
                int len = 0;
                int ch = fgetc(stream);
                if (ch == EOF)
                    return WEOF;
                mbc[len++] = static_cast<char>(ch);

                auto b = static_cast<unsigned char>(ch);
                int want = 1;
                if (b < 0x80)
                    want = 1;
                else if (b >= 0xC2 && b <= 0xDF)
                    want = 2;
                else if (b >= 0xE0 && b <= 0xEF)
                    want = 3;
                else if (b >= 0xF0 && b <= 0xF4)
                    want = 4;
                else
                {
                    // 孤立的续字节或非法的首字节
                    errno = EILSEQ;
                    return WEOF;
                }

                while (len < want)
                {
                    ch = fgetc(stream);
                    if (ch == EOF)
                    {
                        // 多字节字符被截断
                        errno = EILSEQ;
                        return WEOF;
                    }
                    mbc[len++] = static_cast<char>(ch);
                }

                wchar_t wch = 0;
                if (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, mbc, len, &wch, 1) == 0)
                {
                    if (want == 4 && GetLastError() == ERROR_INSUFFICIENT_BUFFER)
                    {
                        // 非 BMP 字符在 UTF-16 下需要一对代理项，单个 wint_t 放不下
                        return 0xFFFD;
                    }
                    errno = EILSEQ;
                    return WEOF;
                }
                return wch;
            }
            else
            {
                // 手工拼出一个 ANSI 多字节字符（ANSI 代码页为单字节或双字节编码）
                // 再用 ANSI locale 解码成宽字符
                char mbc[3]{};
                int ch = fgetc(stream);
                if(ch == EOF)
                    return WEOF;
                mbc[0] = static_cast<char>(ch);
                size_t size = 1;
                auto ansi_locale = aAnsiLocale();
                if(_isleadbyte_l(static_cast<unsigned char>(ch), ansi_locale))
                {
                    // 双字节字符的首字节，再读一个字节
                    ch = fgetc(stream);
                    if(ch == EOF)
                    {
                        // 双字节字符被截断：首字节退回流中，按编码错误处理
                        ungetc(mbc[0], stream);
                        errno = EILSEQ;
                        return WEOF;
                    }
                    mbc[1] = static_cast<char>(ch);
                    size = 2;
                }
                // ANSI locale 下非法的多字节序列（如双字节字符的尾字节不合法）
                wchar_t wch;
                if (_mbtowc_l(&wch, mbc, size, ansi_locale) == -1)
                {
                    errno = EILSEQ;
                    return WEOF;
                }
                return wch;
            }
        }
    }
    // 非控制台流（普通文件、重定向或管道的 stdin 等）：
    // 与标准库 fgetwc 一致，按全局 locale 解码
    return ::fgetwc(stream);
}

char* posix::fgets(char* buf, int size, FILE* stream)
{
    // 文件、管道等不做编码处理
    HANDLE h;
    if (isConsole(stream, h))
    {
        // 这里将控制台输入代码页设置为 UTF-8 后再读，不跟随系统的 ANSI 代码页
        UINT originalCP = ::GetConsoleCP();
        auto guard = aScopeExit([originalCP](){
            ::SetConsoleCP(originalCP);     // 离开作用域（含提前 return）时恢复
        });
        if(originalCP != CP_UTF8)
        {
            if(!::SetConsoleCP(CP_UTF8))
            {
                // 切不到 UTF-8 就无法保证 buf 的编码，按编码错误处理
                DWORD err = ::GetLastError();
                aWarning("SetConsoleCP failed, err: %d", err);
                guard.release();            // 代码页未变，无需恢复
                errno = EILSEQ;
                return nullptr;
            }
        }
        else
        {
            guard.release();                // 本来就是 UTF-8，无需恢复
        }
        // 必须在 guard 仍然有效时读取：
        // 如果把本行提到 if 块外、与末尾的 std::fgets 合并
        // guard 会先恢复代码页，最终读取得到的就不是 UTF-8 了
        return std::fgets(buf, size, stream);
    }
    // 非控制台流：不做编码转换，按流中的原始字节读入
    return std::fgets(buf, size, stream);
}

#else



#endif


namespace{

/// @brief 提取URI的协议名（scheme）
/// @note 只有 "xxx://" 前缀或恰好是 "file:" 才被当作协议，
///       这样 "C:\Users\x"、"E:/tmp/a.txt" 这类普通路径不会被误判成协议
StringView uriScheme(StringView uri)
{
    size_t pos = uri.find(StringView("://"));
    if (pos != StringView::npos && pos > 0)
        return uri.substr(0, pos);
    if (uri.size() >= 5 && aEqualsIgnoreCase(uri.substr(0, 5), StringView("file:")))
        return StringView("file");
    return StringView();
}

/// @brief 是否是网络文件（http、https）
bool uriIsRemote(StringView uri)
{
    const StringView scheme = uriScheme(aStripAsciiWhitespace(uri));
    return aEqualsIgnoreCase(scheme, StringView("http")) ||
           aEqualsIgnoreCase(scheme, StringView("https"));
}

/// @brief 获取十六进制字符对应的数值，非十六进制字符返回-1
int hexDigit(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

/// @brief percent解码（%XX）
std::string percentDecode(StringView str)
{
    std::string result;
    result.reserve(str.size());
    for (size_t i = 0; i < str.size(); ++i)
    {
        if (str[i] == '%' && i + 2 < str.size())
        {
            const int hi = hexDigit(str[i + 1]);
            const int lo = hexDigit(str[i + 2]);
            if (hi >= 0 && lo >= 0)
            {
                result.push_back(static_cast<char>((hi << 4) | lo));
                i += 2;
                continue;
            }
        }
        result.push_back(str[i]);
    }
    return result;
}

/// @brief file: URI 转换为本地文件路径
errc_t fileUriToPath(StringView uri, std::string& path)
{
    StringView rest = uri.substr(5);                        // 去掉 "file:"
    if (rest.starts_with(StringView("//")))
    {
        rest.remove_prefix(2);
        const size_t slash = rest.find('/');
        if (slash == StringView::npos)
        {
            return eErrorInvalidParam;                      // 如 "file://"、"file://host"
        }
        StringView host = rest.substr(0, slash);
        if (!host.empty() && !aEqualsIgnoreCase(host, StringView("localhost")))
        {
            return eErrorUnsupported;                       // 不支持其它主机上的文件，如 "file://host/path"
        }
        rest = rest.substr(slash);                          // 保留前导 '/'
    }
    if (rest.empty())
        return eErrorInvalidParam;

    path = percentDecode(rest);
#ifdef _WIN32
    // "file:///C:/path" → "C:/path"：去掉盘符前的 '/'
    if (path.size() >= 3 && path[0] == '/' && path[2] == ':' &&
        ((path[1] >= 'a' && path[1] <= 'z') || (path[1] >= 'A' && path[1] <= 'Z')))
        path.erase(0, 1);
#endif
    return eNoError;
}

/// @brief 取URI末尾一段作为缓存文件的可读名字（唯一性由哈希保证）
std::string uriCacheName(StringView uri)
{
    const size_t slash = uri.rfind('/');
    StringView name = (slash == StringView::npos) ? uri : uri.substr(slash + 1);

    std::string result = percentDecode(name);
    const size_t query = result.find('?');
    if (query != std::string::npos)
        result.resize(query);

    for (char& c : result)
    {
        const unsigned char u = static_cast<unsigned char>(c);
        if (u < 0x20 || u == '<' || u == '>' || u == ':' || u == '"' ||
            u == '/' || u == '\\' || u == '|' || u == '?' || u == '*')
            c = '_';
    }
    if (result.size() > 64)
        result.resize(64);
    if (result.empty())
        result = "download";
    return result;
}

/// @brief FNV-1a 64位哈希，转成16位小写十六进制
std::string uriCacheHash(StringView uri)
{
    uint64_t hash = 14695981039346656037ULL;                // FNV 偏移基数
    for (size_t i = 0; i < uri.size(); ++i)
    {
        hash ^= static_cast<uint64_t>(static_cast<unsigned char>(uri[i]));
        hash *= 1099511628211ULL;                           // FNV 质数
    }
    char buffer[32];
    snprintf(buffer, sizeof(buffer), "%016llx", static_cast<unsigned long long>(hash));
    return std::string(buffer);
}

/// @brief 缓存文件是否可用（存在且非空）
bool hasCacheFile(const std::string& filepath)
{
    std::error_code ec;
    const bool empty = fs::is_empty(filepath, ec);
    return !ec && !empty;
}


/// @brief 计算月份的文件夹名，形如 "2026-09"
/// @param monthOffset 相对当月的月份偏移：0 表示当月，-1 表示上月
std::string monthName(int monthOffset)
{
    const std::time_t now = std::time(nullptr);
    std::tm tmValue{};
#ifdef _WIN32
    localtime_s(&tmValue, &now);
#else
    localtime_r(&now, &tmValue);
#endif
    // 换算成"自公元 0 年起的月序"再偏移，跨年由整数除法自动归一化
    const int months = (tmValue.tm_year + 1900) * 12 + tmValue.tm_mon + monthOffset;
    char buffer[32]{};
    snprintf(buffer, sizeof(buffer), "%04d-%02d", months / 12, months % 12 + 1);
    return buffer;
}

/// @brief 删除上个月之前的月份文件夹
/// @param keepFrom 保留的起始月份（含），形如 "2026-08"
/// @note 多留一个月的原因：moonName 在进程内是静态缓存的（跨月也稳定），
///       跨月仍在运行的进程还在用上个月的目录，删掉会让它的缓存写入失败
void removeOldMonths(const fs::path& uriDir, const std::string& keepFrom)
{
    // 目录名形如 "2026-09"，补零后字典序即时间序
    for (const auto& entry : fs::directory_iterator(uriDir))
    {
        if (entry.path().filename().string() < keepFrom)
            fs::remove_all(entry.path());
    }
}

/// @brief 构造缓存文件路径与锁文件路径，必要时创建当月的缓存文件夹
errc_t uriCachePath(StringView requestUri, std::string& cacheFile, std::string& lockFile)
{
    std::string cacheDir;
    errc_t rc = aCacheDir(cacheDir);
    if (rc != eNoError || cacheDir.empty())
    {
        aError(_("无法确定缓存文件夹"));
        return eErrorNotFound;
    }

    // 静态变量保证在首次调用时缓存，保证程序运行期间月份文件夹不变（程序跨月也稳定）
    static const std::string moonName = monthName(0);

    const fs::path downloadDir = fs::path(cacheDir) / "download";
    const fs::path monthDir = downloadDir / moonName;
    std::error_code ec;
    // 文件锁不会创建父目录，必须先建好
    if (!fs::is_directory(monthDir, ec))
    {
        if (!fs::create_directories(monthDir, ec) || ec)
        {
            aError(_("无法创建缓存文件夹 '%s'"), monthDir.string().c_str());
            return eErrorInvalidFile;
        }
        // 第一次使用当月文件夹：月份滚动，清掉上个月之前的缓存
        removeOldMonths(downloadDir, monthName(-1));
    }

    const std::string hash = uriCacheHash(requestUri);
    cacheFile = (monthDir / (hash + "_" + uriCacheName(requestUri))).string();
    lockFile = (monthDir / (hash + ".lock")).string();
    return eNoError;
}

/// @brief 持锁读取缓存，缓存缺失或过期时下载
errc_t fetchRemote(const std::string& uri, const std::string& cacheFile, FileLock& lock)
{
    if (lock.lock() != eNoError)
    {
        aError(_("无法获取缓存锁 '%s'"), cacheFile.c_str());
        return eError;
    }

    // 命中检查必须在持锁之后：另一个进程可能刚下载完
    if (hasCacheFile(cacheFile))
        return eNoError;

    // 三参版本 + 空回调：静默下载，不打印进度条
    return aDownloadFile(uri, cacheFile, DownloadProgressCallback{});
}

}   // namespace


errc_t aUriFetch(StringView uri, std::string& filepath)
{
    filepath.clear();
    uri = aStripAsciiWhitespace(uri);
    if (uri.empty())
        return eErrorInvalidParam;

    const StringView scheme = uriScheme(uri);

    // 普通文件路径：原样返回
    if (scheme.empty())
    {
        filepath.assign(uri.data(), uri.size());
        return eNoError;
    }

    // 本地文件URI
    if (aEqualsIgnoreCase(scheme, StringView("file")))
        return fileUriToPath(uri, filepath);

    // 远程资源
    if (!aEqualsIgnoreCase(scheme, StringView("http")) &&
        !aEqualsIgnoreCase(scheme, StringView("https")))
    {
        aError(_("不支持的URI协议: %.*s"), static_cast<int>(scheme.size()), scheme.data());
        return eErrorUnsupported;
    }

    // fragment 不参与请求，也不参与缓存键
    StringView request = uri;
    const size_t fragmentPos = request.find('#');
    if (fragmentPos != StringView::npos)
        request = request.substr(0, fragmentPos);
    const std::string requestUri(request.data(), request.size());

    std::string cacheFile;
    std::string lockFile;
    errc_t rc = uriCachePath(request, cacheFile, lockFile);
    if (rc != eNoError)
        return rc;

    FileLock lock(lockFile);
    rc = fetchRemote(requestUri, cacheFile, lock);
    if (rc != eNoError)
        return rc;

    filepath = cacheFile;
    return eNoError;
}


std::FILE* uriopen(const char* uri, const char* mode)
{
    if (uri == nullptr || mode == nullptr)
    {
        errno = EINVAL;
        return nullptr;
    }
    // 网络文件只支持只读模式：远程资源只能下载缓存副本，无法回写
    if (uriIsRemote(uri) && strcmp(mode, "r") != 0 && strcmp(mode, "rb") != 0)
    {
        aError(_("网络文件只支持 'r'、'rb' 模式，不支持 '%s'"), mode);
        errno = EINVAL;
        return nullptr;
    }

    std::string filepath;
    const errc_t rc = aUriFetch(StringView(uri), filepath);
    if (rc != eNoError)
    {
        // 统一成"打不开"的语义，便于调用方使用 perror
        switch (rc)
        {
        case eErrorNotFound:
        case eErrorInvalidFile: errno = ENOENT; break;
        case eErrorInvalidParam:
        case eErrorUnsupported: errno = EINVAL; break;
        default:                errno = EIO;    break;
        }
        return nullptr;
    }

    // mode 原样透传，本地文件与 fopen 完全一致
    return posix::fopen(filepath.c_str(), mode);
}


int ast_printf(const char* format, ...)
{
    va_list args;
    int result;
    va_start(args, format);
    result = posix::vprintf(format, args);
    va_end(args);
    return result;
}


int aPrintLink(StringView text, StringView link)
{
    return posix::printf(
        "\033]8;;%.*s\033\\%.*s\033]8;;\033\\",
        static_cast<int>(link.size()), link.data(),
        static_cast<int>(text.size()), text.data()
    );
}


int aCurrentLineNumber(std::FILE *file)
{
    if (file == NULL) {
        return -1;  // 错误：文件指针为空
    }
    
    long currentPos = ftell(file);  // 保存当前位置
    if (currentPos == -1L) {
        aError(_("获取文件位置失败"));
        return -1;  // 错误：无法获取文件位置
    }
    
    // 移动到文件开头
    if (fseek(file, 0, SEEK_SET) != 0) {
        aError(_("移动文件指针到开头失败"));
        return -1;  // 错误：无法移动文件指针到开头
    }
    
    int lineCount = 1;  // 行号从1开始
    int ch;
    
    // 从文件开头读取到当前位置，统计换行符
    while ((ch = fgetc(file)) != EOF && ftell(file) <= currentPos) {
        if (ch == '\n') {
            lineCount++;
        }
    }
    
    // 恢复原始位置
    if (fseek(file, currentPos, SEEK_SET) != 0) {
        aError(_("移动文件指针到原始位置失败"));
        return -1;  // 错误：无法移动文件指针到原始位置
    }
    
    return lineCount;
}

errc_t aGetFilePath(std::FILE *file, std::string &filepath)
{
    if (file == NULL) {
        return eErrorNullInput;
    }

#ifdef _WIN32
    // Windows平台实现
    HANDLE hFile = (HANDLE)_get_osfhandle(_fileno(file));
    if (hFile == INVALID_HANDLE_VALUE) {
        aError(_("获取文件句柄失败"));
        return eErrorInvalidFile;
    }

    // 首先尝试获取路径大小
    DWORD pathSize = GetFinalPathNameByHandleW(hFile, NULL, 0, FILE_NAME_NORMALIZED);
    if (pathSize == 0) {
        aError(_("获取文件路径大小失败"));
        return eErrorInvalidParam;
    }

    // 分配缓冲区并获取路径
    std::wstring wpath(pathSize, L'\0');
    pathSize = GetFinalPathNameByHandleW(hFile, &wpath[0], pathSize, FILE_NAME_NORMALIZED);
    if (pathSize == 0) {
        aError(_("获取文件路径失败"));
        return eErrorInvalidParam;
    }

    // 移除"\\?\"前缀（如果存在）
    if (wpath.size() >= 4 && wpath.substr(0, 4) == L"\\\\?\\") {
        wpath = wpath.substr(4);
    }

    // 转换为UTF-8
    aWideToUtf8(wpath.c_str(), filepath);
    return eNoError;
#else
    // POSIX平台实现
    int fd = fileno(file);
    if (fd == -1) {
        aError(_("获取文件描述符失败"));
        return eErrorInvalidParam;
    }

    char path[PATH_MAX]{'\0'};

    // 通过readlink获取路径
    char proc_path[256];
    snprintf(proc_path, sizeof(proc_path), "/proc/self/fd/%d", fd);
    ssize_t len = readlink(proc_path, path, sizeof(path) - 1);
    if (len != -1){
        filepath = std::string(path, len);
        return eNoError;
    } 

    // 使用fcntl获取路径
    #ifdef F_GETPATH
    if (fcntl(fd, F_GETPATH, path) != -1) {
        filepath = path;
        return eNoError;
    }
    #endif

    return eErrorInvalidParam;
#endif
}

AST_NAMESPACE_END
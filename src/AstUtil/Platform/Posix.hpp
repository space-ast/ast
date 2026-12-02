///
/// @file      posix.hpp
/// @brief     posix 相关函数
/// @details   可移植操作系统接口(Portable Operating System Interface)
/// @author    axel
/// @date      2026-02-01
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

#pragma once

#include "AstGlobal.h"
#include "AstUtil/IO.hpp"               // for functions such as printf, fopen
#include "AstUtil/StringPosix.hpp"      // for functions such as strcasecmp, strncasecmp

#include <cstdlib>                      // for std::getenv
#include <cstdio>                       // for FILE
#include <cstring>

#ifdef _WIN32
#include <sys/types.h>
#include <fcntl.h>
#include <io.h>                         // for _isatty, _fileno
#include <process.h>                    // for _getpid
#include <sys/stat.h>                   // for fstat
#include <direct.h>                     // for _rmdir
#else
#include <unistd.h>                     // for isatty, fileno, rmdir
#include <sys/stat.h>                   // for fstat
#endif

AST_NAMESPACE_BEGIN

/// @brief 空设备路径
#ifdef _WIN32
#define A_NULL_DEVICE "NUL"
#else
#define A_NULL_DEVICE "/dev/null"
#endif

/// @brief posix 函数
/// @details  该命名空间包含了可移植操作系统接口(posix)所定义的函数，
///           并屏蔽了不同操作系统之间的差异。
/// @ingroup Platform
namespace posix
{
#if defined(_WIN32) || defined(AST_PARSED_BY_DOXYGEN)
    // typedef struct _stat stat;
    using stat = struct ::_stat;
    
    /// @brief 获取文件流的文件描述符
    /// @param file 文件流指针
    /// @return 文件描述符
    A_ALWAYS_INLINE
    int fileno(FILE* file)
    {
        return ::_fileno(file);
    }


    /// @brief 判断文件描述符是否为终端
    /// @param fd 文件描述符
    /// @return 如果是终端则返回非0值，否则返回0
    A_ALWAYS_INLINE
    int isatty(int fd)
    {
        return ::_isatty(fd);
    }

    /// @brief 获取当前进程 ID
    /// @return 当前进程 ID
    A_ALWAYS_INLINE
    int getpid()
    {
        return ::_getpid();
    }

    /// @brief 获取文件状态
    /// @param fd 文件描述符
    /// @param buf 指向stat结构体的指针
    /// @return 如果成功则返回0，否则返回-1
    A_ALWAYS_INLINE
    int fstat(int fd, stat* buf)
    {
        return ::_fstat(fd, buf);
    }

    /// @brief 创建子进程并建立管道流
    /// @param command 要执行的命令字符串
    /// @param mode 打开模式："r" 读取子进程标准输出，"w" 写入子进程标准输入
    /// @return 成功返回指向 FILE 的流指针，失败返回 nullptr
    A_ALWAYS_INLINE
    std::FILE* (popen)(const char* command, const char* mode)
    {
        return ::_popen(command, mode);
    }

    /// @brief 关闭 popen 返回的流，并等待子进程结束
    /// @param file popen 返回的流指针
    /// @return 失败返回 -1；成功返回子进程终止状态
    A_ALWAYS_INLINE
    int (pclose)(FILE *file)
    {
        return ::_pclose(file);
    }

    /// @brief 复制文件描述符
    /// @param fd 源文件描述符
    /// @return 成功返回新的文件描述符，失败返回 -1
    A_ALWAYS_INLINE
    int dup(int fd)
    {
        return ::_dup(fd);
    }

    /// @brief 将文件描述符复制到指定目标描述符
    ///        如果目标描述符 fd2 已打开，则先关闭它
    /// @param fd  源文件描述符
    /// @param fd2 目标文件描述符
    /// @return 成功返回 fd2，失败返回 -1
    A_ALWAYS_INLINE
    int dup2(int fd, int fd2)
    {
        return ::_dup2(fd, fd2);
    }
    
    /// @brief 删除目录
    /// @param path 目录路径
    /// @return 如果成功则返回0，否则返回-1
    AST_UTIL_API
    int rmdir(const char* path);

    /// @brief 改变当前工作目录
    /// @param path 目录路径
    /// @return 如果成功则返回0，否则返回-1
    AST_UTIL_API
    int chdir(const char* path);

    /// @brief 获取当前工作目录
    /// @param buf 指向字符数组的指针，用于存储当前工作目录的路径
    /// @param size buf数组的大小
    /// @return 如果成功则返回buf，否则返回nullptr
    AST_UTIL_API
    char* getcwd(char* buf, size_t size);

    using ::fdopen;
    using ::read;
    using ::write;
    using ::close;
    using ::abort;
#else
    using ::fileno;
    using ::isatty;
    using ::stat;
    using ::getpid;
    using ::fstat;
    using ::popen;
    using ::pclose;
    using ::dup;
    using ::dup2;
    using ::rmdir;
    using ::chdir;
    using ::getcwd;
    using ::fdopen;
    using ::read;
    using ::write;
    using ::close;
    using ::abort;

#endif

#if defined(__BORLANDC__) || defined(__SunOS_5_8) || defined(__SunOS_5_9)
    /// @brief 获取环境变量的值
    /// @param name 环境变量名
    /// @return 环境变量的值，如果不存在则返回nullptr
    A_ALWAYS_INLINE
    const char* getenv(const char* name){
        const char* const env = std::getenv(name);
        return (env != nullptr && env[0] != '\0') ? env : nullptr;
    }
#else
    using std::getenv;
#endif


}
AST_NAMESPACE_END

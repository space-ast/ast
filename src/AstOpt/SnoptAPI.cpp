/// @file      SnoptAPI.cpp
/// @brief
/// @details   ~
/// @author    axel
/// @date      27.11.2025
/// @copyright 版权所有 (C) 2025-present, ast项目.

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


#include "AstUtil/LibraryLoader.hpp"
#include "AstUtil/FileSystem.hpp"
#include "AstUtil/Logger.hpp"
#include "AstUtil/Posix.hpp"
#include "SnoptAPI.hpp"
#include <mutex>

#define AST_SNOPT_LIB_NAME      "csnopt"
#define AST_SNOPT_LIB_NAME_ALT  "snopt"


AST_NAMESPACE_BEGIN

SnoptAPI *SnoptAPI::Instance()
{
    static SnoptAPI instance;
    return &instance;
}

SnoptAPI::~SnoptAPI()
{
    unload();
}

errc_t SnoptAPI::load()
{
    std::lock_guard<std::mutex> lock(mutex_);
    if (library_)
        return eNoError;
    std::vector<std::string> dirpaths {std::string(), aLibDir(), fs::current_path()};
    const char* libnames[] = {AST_SNOPT_LIB_NAME, AST_SNOPT_LIB_NAME_ALT};
    for (auto libname : libnames)
    {
        for (auto dirpath : dirpaths)
        {
            std::string libpath;
            if (!dirpath.empty())
                libpath = dirpath + "/" + libname;
            else
                libpath = libname;
            if (loadNoLock(StringView(libpath)) == eNoError)
                return eNoError;
        }
    }
    return loadNoLock(posix::getenv("AST_SNOPT_SHARED_LIB"));
}

errc_t SnoptAPI::load(StringView sharedLibPath)
{
    std::lock_guard<std::mutex> lock(mutex_);
    return loadNoLock(sharedLibPath);
}

errc_t SnoptAPI::loadNoLock(StringView sharedLibPath)
{
    auto* library = aLoadLibrary(sharedLibPath);
    if (!library) {
        return eError;
    }
    SnoptFunctions functions;
    functions.snopta_ = decltype(&snoptproto::snopta_)(aGetProcAddress(library, A_STR(snopta_)));
    functions.sninit_ = decltype(&snoptproto::sninit_)(aGetProcAddress(library, A_STR(sninit_)));
    functions.snjac_  = decltype(&snoptproto::snjac_) (aGetProcAddress(library, A_STR(snjac_)));
    functions.snmema_ = decltype(&snoptproto::snmema_)(aGetProcAddress(library, A_STR(snmema_)));
    functions.sngeti_ = decltype(&snoptproto::sngeti_)(aGetProcAddress(library, A_STR(sngeti_)));
    functions.sngetr_ = decltype(&snoptproto::sngetr_)(aGetProcAddress(library, A_STR(sngetr_)));
    functions.snseti_ = decltype(&snoptproto::snseti_)(aGetProcAddress(library, A_STR(snseti_)));
    functions.snsetr_ = decltype(&snoptproto::snsetr_)(aGetProcAddress(library, A_STR(snsetr_)));
    functions.snset_  = decltype(&snoptproto::snset_) (aGetProcAddress(library, A_STR(snset_)));

    for (auto func : functions) 
    {
        if (func == nullptr) 
        {
            // 如果有任何一个函数加载失败，则认为整个加载失败
            aFreeLibrary(library);
            return eError;
        }
    }
    static_cast<SnoptFunctions&>(*this) = functions;
    void* oldLibrary = library_;
    library_ = library;
    if (oldLibrary)
        aFreeLibrary(oldLibrary);
    return eNoError;
}

void SnoptAPI::unload()
{
    std::lock_guard<std::mutex> lock(mutex_);
    if (library_) {
        aFreeLibrary(library_);
        library_ = nullptr;
    }
}

SnoptAPI* aSnopt_Load(const char* sharedLibPath)
{
    auto api = SnoptAPI::Instance();
    if(api->load(sharedLibPath) == eNoError)
        return api;
    return nullptr;
}

void aSnopt_Unload()
{
    auto api = SnoptAPI::Instance();
    api->unload();
}


SnoptAPI* aSnopt_Find()
{
    auto api = SnoptAPI::Instance();
    if(api->isLoaded())
        return api;
    if(api->load() == eNoError)
        return api;
    return nullptr;
}

SnoptAPI* aSnopt_Get()
{
    auto api = SnoptAPI::Instance();
    if(api->isLoaded())
        return api;
    return nullptr;
}


AST_NAMESPACE_END

///
/// @file      Win32.cpp
/// @brief     Windows 平台相关接口的实现
/// @details   目前实现注册表读取。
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

#include "Win32.hpp"

#include "AstUtil/Encode.hpp"
#include "AstUtil/StringView.hpp"
#include "AstUtil/StringUtil.hpp"

#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#if defined(_WIN32)

#   ifndef WIN32_LEAN_AND_MEAN
#       define WIN32_LEAN_AND_MEAN
#   endif
#   ifndef NOMINMAX
#       define NOMINMAX
#   endif
#   include <Windows.h>

AST_NAMESPACE_BEGIN

namespace {

/// 根键名与根键句柄的对应关系，长名和短名都列出来，比较时不用再做映射
struct RegistryRoot
{
    const char* name;   ///< 根键名
    HKEY key;           ///< 根键句柄
};

/// 支持的根键
const RegistryRoot kRegistryRoots[] = {
    {"HKEY_CLASSES_ROOT",   HKEY_CLASSES_ROOT},
    {"HKCR",                HKEY_CLASSES_ROOT},
    {"HKEY_CURRENT_USER",   HKEY_CURRENT_USER},
    {"HKCU",                HKEY_CURRENT_USER},
    {"HKEY_LOCAL_MACHINE",  HKEY_LOCAL_MACHINE},
    {"HKLM",                HKEY_LOCAL_MACHINE},
    {"HKEY_USERS",          HKEY_USERS},
    {"HKU",                 HKEY_USERS},
    {"HKEY_CURRENT_CONFIG", HKEY_CURRENT_CONFIG},
    {"HKCC",                HKEY_CURRENT_CONFIG},
};



/// 把 "<根键>\<子键>" 拆成根键句柄和子键
errc_t aParseRegistryPath(StringView path, HKEY& root, std::string& subKey)
{
    if (path.empty())
        return eErrorInvalidParam;

    // 只有 '\' 是分隔符；'/' 在注册表键名里是合法字符，原样保留
    const size_t pos = path.find('\\');
    const StringView head = path.substr(0, pos);
    StringView tail;
    if (pos != StringView::npos && pos + 1 < path.size())
        tail = path.substr(pos + 1);

    HKEY key = nullptr;
    for (const RegistryRoot& item : kRegistryRoots)
    {
        if (aEqualsIgnoreCase(head, item.name))
        {
            key = item.key;
            break;
        }
    }
    if (key == nullptr)
        return eErrorInvalidParam;      // 不认识的根键

    root = key;
    subKey.clear();
    if (!tail.empty())
        subKey.assign(tail.data(), tail.size());

    // 去掉首尾多余的分隔符，例如 "HKCU\\Software\\" -> "Software"
    while (!subKey.empty() && subKey.back() == '\\')
        subKey.pop_back();
    const size_t begin = subKey.find_first_not_of('\\');
    if (begin == std::string::npos)
        subKey.clear();
    else if (begin > 0)
        subKey.erase(0, begin);

    return eNoError;
}

/// Win32 错误码 -> 项目错误码
errc_t aRegistryError(LSTATUS status)
{
    switch (status)
    {
    case ERROR_FILE_NOT_FOUND:          // 键里的值不存在
    case ERROR_PATH_NOT_FOUND:          // 注册表键不存在
        return eErrorNotFound;
    case ERROR_ACCESS_DENIED:           // 权限不足，例如读取被 ACL 保护的值
        return eErrorReadonly;
    case ERROR_INVALID_PARAMETER:
    case ERROR_INVALID_HANDLE:
        return eErrorInvalidParam;
    default:
        return eError;
    }
}

/// 把字节数据按 wchar_t 解释
std::wstring aRegistryRawWide(const std::vector<BYTE>& data)
{
    wchar_t* wide = (wchar_t*)data.data();
    size_t count = data.size() / sizeof(wchar_t);
    if (count == 0)
        return std::wstring();
    while(count > 0 && wide[count - 1] == L'\0')
        --count;

    // 数据不保证以 NUL 结尾，也不保证 wchar_t 对齐，先整体拷贝
    std::wstring text(count, L'\0');
    std::memcpy(&text[0], wide, count * sizeof(wchar_t));
    return text;
}

/// 展开单个 NUL 分隔段里的 %VAR% 环境变量；失败时原样返回
/// @param segment 指向以 NUL 结尾的段，可直接用原缓冲区里的段首（段尾的 NUL 或 string 结尾的 NUL）
std::wstring aExpandEnvironmentSegment(const wchar_t* segment)
{
    const DWORD required = ExpandEnvironmentStringsW(segment, nullptr, 0);
    if (required == 0)
        return segment;

    std::wstring expanded(required, L'\0');
    const DWORD written = ExpandEnvironmentStringsW(segment, &expanded[0], required);
    if (written == 0 || written > required)
        return segment;

    expanded.resize(written - 1);       // 去掉结尾 NUL
    return expanded;
}

/// 展开 %VAR% 环境变量；数据里以 NUL 分隔的每一段分别展开，NUL 分隔符保留
std::wstring aExpandEnvironment(const std::wstring& text)
{
    std::wstring expanded;
    expanded.reserve(text.size());

    size_t start = 0;
    for (;;)
    {
        expanded += aExpandEnvironmentSegment(text.c_str() + start);
        const size_t end = text.find(L'\0', start);
        if (end == std::wstring::npos)
            break;

        expanded.push_back(L'\0');      // 恢复段间分隔符
        start = end + 1;
    }
    return expanded;
}

/// 把 RegQueryValueExW 取到的原始数据按类型解码成 Any
errc_t aDecodeRegistryValue(DWORD type, const std::vector<BYTE>& data, Any& value)
{
    switch (type)
    {
    case REG_SZ:
    case REG_EXPAND_SZ:
    {
        std::wstring text = aRegistryRawWide(data);
        if (type == REG_EXPAND_SZ)
            text = aExpandEnvironment(text);

        std::string utf8 = aWideToUtf8(text);
        value = utf8;
        return eNoError;
    }
    case REG_MULTI_SZ:
    {
        // 以双 NUL 结尾的字符串列表；不能先截断到第一个 NUL
        const std::wstring raw = aRegistryRawWide(data);
        std::vector<std::string> list;
        size_t start = 0;
        while (start < raw.size())
        {
            const size_t end = raw.find(L'\0', start);
            const size_t stop = (end == std::wstring::npos) ? raw.size() : end;
            if (stop == start)
                break;                  // 空串表示列表结束

            std::string item;
            const errc_t err = aWideToUtf8(raw.substr(start, stop - start).c_str(), item);
            if (err != eNoError)
                return err;

            list.push_back(item);
            start = stop + 1;
        }

        value = list;
        return eNoError;
    }
    case REG_DWORD:
    {
        if (data.size() < sizeof(uint32_t))
            return eErrorInvalidValue;

        uint32_t number = 0;
        std::memcpy(&number, data.data(), sizeof(number));
        value = number;
        return eNoError;
    }
    case REG_QWORD:
    {
        if (data.size() < sizeof(uint64_t))
            return eErrorInvalidValue;

        uint64_t number = 0;
        std::memcpy(&number, data.data(), sizeof(number));
        value = number;
        return eNoError;
    }
    case REG_BINARY:
        value = data;
        return eNoError;
    default:
        return eErrorUnsupported;
    }
}

/// 读取一个值并解码；value 在失败时保持不变
errc_t aQueryRegistryValue(HKEY hKey, const wchar_t* valueName, Any& value)
{
    // 值的类型和长度可能在两次查询之间被其它进程改动，最多重试两次
    DWORD type = 0;
    std::vector<BYTE> data;
    bool fetched = false;
    for (int attempt = 0; attempt < 3; ++attempt)
    {
        DWORD bytes = 0;
        LSTATUS status = RegQueryValueExW(hKey, valueName, nullptr, &type, nullptr, &bytes);
        if (status != ERROR_SUCCESS)
            return aRegistryError(status);

        if (bytes == 0)
        {
            // 零长度的值：不再查询数据，交给解码函数按类型处理
            data.clear();
            fetched = true;
            break;
        }

        data.resize(bytes);
        DWORD read = bytes;
        status = RegQueryValueExW(hKey, valueName, nullptr, &type, data.data(), &read);
        if (status == ERROR_MORE_DATA)
            continue;                   // 值变大了，重新取长度
        if (status != ERROR_SUCCESS)
            return aRegistryError(status);

        data.resize(read);
        fetched = true;
        break;
    }
    if (!fetched)
        return eErrorBusy;              // 值在读取过程中一直在变

    return aDecodeRegistryValue(type, data, value);
}

} // namespace

errc_t aGetRegistryValue(StringView key, StringView valueName, Any& value)
{
    HKEY root = nullptr;
    std::string subKey;
    errc_t err = aParseRegistryPath(key, root, subKey);
    if (err != eNoError)
        return err;

    // 子键为空时直接用根键句柄，不打开也不关闭
    HKEY hKey = root;
    bool opened = false;
    if (!subKey.empty())
    {
        std::wstring subKeyW = aUtf8ToWide(subKey);
        const LSTATUS status = RegOpenKeyExW(root, subKeyW.c_str(), 0, KEY_QUERY_VALUE, &hKey);
        if (status != ERROR_SUCCESS)
            return aRegistryError(status);
        opened = true;
    }
    
    // 值名为空表示该键的默认值，此时要把 nullptr 传给 Win32
    std::wstring valueNameW;
    const wchar_t* name = nullptr;
    if (!valueName.empty())
    {
        valueNameW = aUtf8ToWide(valueName);
        name = valueNameW.c_str();
    }
    err = aQueryRegistryValue(hKey, name, value);

    if (opened)
        RegCloseKey(hKey);
    return err;
}

Any aGetRegistryValue(StringView key, StringView valueName)
{
    Any value;
    (void)aGetRegistryValue(key, valueName, value);
    return value;
}

AST_NAMESPACE_END

#endif // _WIN32

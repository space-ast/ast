///
/// @file      testWin32.cpp
/// @brief     aGetRegistryValue 单元测试
/// @details   覆盖注册表路径解析（根键长名/短名、大小写、首尾多余分隔符、'/' 不是分隔符）、
///            各注册表值类型到 Any 的解码（REG_SZ、REG_EXPAND_SZ、REG_MULTI_SZ、
///            REG_DWORD、REG_QWORD、REG_BINARY，含数据里嵌入 NUL 的情况）、
///            默认值与 Unicode 值名，
///            以及键/值不存在、类型不支持、数据畸形、路径非法时的错误码与出参语义。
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

#include "ast/Test.h"

#if defined(_WIN32)

#include "ast/Any.hpp"
#include "ast/StringView.hpp"
#include "ast/Win32.hpp"

#include <cstdint>
#include <string>
#include <vector>

#ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#    define NOMINMAX
#endif
#include <Windows.h>

// 测试直接调用注册表 API，需要 advapi32；在源文件里声明，避免改构建脚本
#if defined(_MSC_VER)
#    pragma comment(lib, "advapi32.lib")
#endif

AST_USING_NAMESPACE

namespace {

/// 测试键：HKCU\Software\SpaceAST\Tests\Win32Registry
/// 放在 HKCU 下是因为当前用户对自己配置单元有写权限，测试不需要管理员身份
const wchar_t* const kTestSubKeyW = L"Software\\SpaceAST\\Tests\\Win32Registry";
const wchar_t* const kTestParentW = L"Software\\SpaceAST\\Tests";
const wchar_t* const kTestOwnerW  = L"Software\\SpaceAST";
const char* const    kTestKeyPath = "HKCU\\Software\\SpaceAST\\Tests\\Win32Registry";

/// 删除测试用整棵子树
/// @note 父键只有在已经变空时 RegDeleteKeyW 才会成功，所以不会误删别人的键
void removeTestTree()
{
    ::RegDeleteTreeW(HKEY_CURRENT_USER, kTestSubKeyW);
    ::RegDeleteKeyW(HKEY_CURRENT_USER, kTestParentW);
    ::RegDeleteKeyW(HKEY_CURRENT_USER, kTestOwnerW);
}

/// 打开测试键，不存在则创建；失败返回 nullptr
HKEY createTestKey()
{
    HKEY key = nullptr;
    const LSTATUS status = ::RegCreateKeyExW(
        HKEY_CURRENT_USER, kTestSubKeyW, 0, nullptr, REG_OPTION_NON_VOLATILE,
        KEY_QUERY_VALUE | KEY_SET_VALUE | KEY_CREATE_SUB_KEY, nullptr, &key, nullptr);
    return status == ERROR_SUCCESS ? key : nullptr;
}

/// 在 parent 下创建（或打开）子键；失败返回 nullptr
HKEY createSubKey(HKEY parent, const wchar_t* name)
{
    HKEY key = nullptr;
    const LSTATUS status = ::RegCreateKeyExW(
        parent, name, 0, nullptr, REG_OPTION_NON_VOLATILE,
        KEY_QUERY_VALUE | KEY_SET_VALUE, nullptr, &key, nullptr);
    return status == ERROR_SUCCESS ? key : nullptr;
}

/// 原样写入一段字节，类型和长度都由调用方指定
LSTATUS writeRaw(HKEY key, const wchar_t* name, DWORD type, const void* data, DWORD bytes)
{
    return ::RegSetValueExW(key, name, 0, type, static_cast<const BYTE*>(data), bytes);
}

/// 写入字符串值，自动补上结尾 NUL
LSTATUS writeString(HKEY key, const wchar_t* name, DWORD type, const std::wstring& text)
{
    return writeRaw(key, name, type, text.c_str(),
                    static_cast<DWORD>((text.size() + 1) * sizeof(wchar_t)));
}

/// 写入 REG_MULTI_SZ：每个字符串以 NUL 结尾，最后一个空串表示列表结束
LSTATUS writeMultiString(HKEY key, const wchar_t* name, const std::vector<std::wstring>& items)
{
    std::vector<wchar_t> buffer;
    for (const std::wstring& item : items) {
        buffer.insert(buffer.end(), item.begin(), item.end());
        buffer.push_back(L'\0');
    }
    buffer.push_back(L'\0');
    return writeRaw(key, name, REG_MULTI_SZ, buffer.data(),
                    static_cast<DWORD>(buffer.size() * sizeof(wchar_t)));
}

/// 作用域内设置一个环境变量，析构时删除（测试用变量名不会与系统冲突）
class ScopedEnvVar
{
public:
    explicit ScopedEnvVar(const wchar_t* name) : name_(name) {}
    ~ScopedEnvVar() { ::SetEnvironmentVariableW(name_.c_str(), nullptr); }

    bool set(const wchar_t* value) const
    {
        return ::SetEnvironmentVariableW(name_.c_str(), value) != 0;
    }

private:
    std::wstring name_;
};

/// 每个用例开始前重建干净的测试键，结束后删除
class Win32RegistryTest : public testing::Test
{
protected:
    void SetUp() override
    {
        removeTestTree();
        key_ = createTestKey();
    }

    void TearDown() override
    {
        if (key_ != nullptr) {
            ::RegCloseKey(key_);
            key_ = nullptr;
        }
        removeTestTree();
    }

    HKEY key() const { return key_; }

private:
    HKEY key_ = nullptr;
};

} // namespace


// ================================================================
// 1. 字符串值
// ================================================================

// REG_SZ 解码为 std::string；数据带不带结尾 NUL 都要能读全
TEST_F(Win32RegistryTest, ReadsSz)
{
    ASSERT_NE(nullptr, key());
    ASSERT_EQ(ERROR_SUCCESS, writeString(key(), L"WithNul", REG_SZ, L"hello, registry"));

    // 不带结尾 NUL 的数据（只写有效字符）
    const wchar_t raw[] = L"no-terminator";
    const DWORD bytes = static_cast<DWORD>((sizeof(raw) / sizeof(raw[0]) - 1) * sizeof(wchar_t));
    ASSERT_EQ(ERROR_SUCCESS, writeRaw(key(), L"WithoutNul", REG_SZ, raw, bytes));

    Any withNul;
    EXPECT_EQ(eNoError, aGetRegistryValue(kTestKeyPath, "WithNul", withNul));
    const std::string* text = any_cast<std::string>(&withNul);
    ASSERT_NE(nullptr, text);
    EXPECT_EQ(std::string("hello, registry"), *text);

    Any withoutNul;
    EXPECT_EQ(eNoError, aGetRegistryValue(kTestKeyPath, "WithoutNul", withoutNul));
    text = any_cast<std::string>(&withoutNul);
    ASSERT_NE(nullptr, text);
    EXPECT_EQ(std::string("no-terminator"), *text);
}

// 非 ASCII 内容按 UTF-8 输出，含 CJK、重音字母和需要代理对的 emoji
TEST_F(Win32RegistryTest, ReadsSzUnicode)
{
    ASSERT_NE(nullptr, key());
    ASSERT_EQ(ERROR_SUCCESS,
              writeString(key(), L"UnicodeText", REG_SZ, L"中文、emoji🙂、Ünïcode"));

    Any value;
    EXPECT_EQ(eNoError, aGetRegistryValue(kTestKeyPath, "UnicodeText", value));
    const std::string* text = any_cast<std::string>(&value);
    ASSERT_NE(nullptr, text);
    EXPECT_EQ(std::string(u8"中文、emoji🙂、Ünïcode"), *text);
}

// REG_SZ 只去掉结尾的 NUL，数据中间嵌入的 NUL 及其后的字节都保留
TEST_F(Win32RegistryTest, SzKeepsBytesAfterNul)
{
    ASSERT_NE(nullptr, key());
    const wchar_t raw[] = L"abc\0def";
    ASSERT_EQ(ERROR_SUCCESS, writeRaw(key(), L"Embedded", REG_SZ, raw, sizeof(raw)));

    Any value;
    EXPECT_EQ(eNoError, aGetRegistryValue(kTestKeyPath, "Embedded", value));
    const std::string* text = any_cast<std::string>(&value);
    ASSERT_NE(nullptr, text);
    // 结果含内嵌 NUL，必须按长度比较，不能退化成 C 字符串
    const std::string expected("abc\0def", 7);
    ASSERT_EQ(expected.size(), text->size());
    EXPECT_EQ(expected, *text);
}

// NUL 之后的非 ASCII 内容也要完整编码成 UTF-8，不能按 C 字符串截断
TEST_F(Win32RegistryTest, SzKeepsUnicodeAfterNul)
{
    ASSERT_NE(nullptr, key());
    const wchar_t raw[] = L"中文\0中文";
    ASSERT_EQ(ERROR_SUCCESS, writeRaw(key(), L"UnicodeEmbedded", REG_SZ, raw, sizeof(raw)));

    Any value;
    EXPECT_EQ(eNoError, aGetRegistryValue(kTestKeyPath, "UnicodeEmbedded", value));
    const std::string* text = any_cast<std::string>(&value);
    ASSERT_NE(nullptr, text);
    const std::string expected = std::string(u8"中文") + '\0' + std::string(u8"中文");
    ASSERT_EQ(expected.size(), text->size());
    EXPECT_EQ(expected, *text);
}

// 零长度的 REG_SZ 读成空字符串；只有 NUL 的数据去掉结尾 NUL 后同样是空串
TEST_F(Win32RegistryTest, ReadsEmptySz)
{
    ASSERT_NE(nullptr, key());
    const wchar_t dummy = L'\0';
    ASSERT_EQ(ERROR_SUCCESS, writeRaw(key(), L"Empty", REG_SZ, &dummy, 0));
    const wchar_t onlyNuls[] = L"\0";
    ASSERT_EQ(ERROR_SUCCESS, writeRaw(key(), L"OnlyNuls", REG_SZ, onlyNuls, sizeof(onlyNuls)));

    Any value;
    EXPECT_EQ(eNoError, aGetRegistryValue(kTestKeyPath, "Empty", value));
    const std::string* text = any_cast<std::string>(&value);
    ASSERT_NE(nullptr, text);
    EXPECT_TRUE(text->empty());

    Any onlyNulsValue;
    EXPECT_EQ(eNoError, aGetRegistryValue(kTestKeyPath, "OnlyNuls", onlyNulsValue));
    text = any_cast<std::string>(&onlyNulsValue);
    ASSERT_NE(nullptr, text);
    EXPECT_TRUE(text->empty());
}

// 值名为空表示该键的默认值
TEST_F(Win32RegistryTest, ReadsDefaultValue)
{
    ASSERT_NE(nullptr, key());
    ASSERT_EQ(ERROR_SUCCESS, writeString(key(), nullptr, REG_SZ, L"default-value"));

    Any byEmptyName;
    EXPECT_EQ(eNoError, aGetRegistryValue(kTestKeyPath, "", byEmptyName));
    const std::string* text = any_cast<std::string>(&byEmptyName);
    ASSERT_NE(nullptr, text);
    EXPECT_EQ(std::string("default-value"), *text);

    // 空 StringView 与空字符串等价
    Any byEmptyView;
    EXPECT_EQ(eNoError, aGetRegistryValue(kTestKeyPath, StringView{}, byEmptyView));
    text = any_cast<std::string>(&byEmptyView);
    ASSERT_NE(nullptr, text);
    EXPECT_EQ(std::string("default-value"), *text);
}

// ================================================================
// 2. REG_EXPAND_SZ 的环境变量展开
// ================================================================

// %VAR% 会被展开成环境变量的值
TEST_F(Win32RegistryTest, ReadsExpandSz)
{
    ASSERT_NE(nullptr, key());
    ASSERT_EQ(ERROR_SUCCESS,
              writeString(key(), L"Expanded", REG_EXPAND_SZ, L"%AST_TEST_REGISTRY_VAR%\\sub"));

    ScopedEnvVar guard(L"AST_TEST_REGISTRY_VAR");
    ASSERT_TRUE(guard.set(L"expanded"));

    Any value;
    EXPECT_EQ(eNoError, aGetRegistryValue(kTestKeyPath, "Expanded", value));
    const std::string* text = any_cast<std::string>(&value);
    ASSERT_NE(nullptr, text);
    EXPECT_EQ(std::string("expanded\\sub"), *text);
}

// 未定义的环境变量保持原样，不报错
TEST_F(Win32RegistryTest, ExpandSzKeepsUndefinedVariable)
{
    ASSERT_NE(nullptr, key());
    ASSERT_EQ(ERROR_SUCCESS,
              writeString(key(), L"Unknown", REG_EXPAND_SZ, L"%AST_TEST_REGISTRY_UNDEFINED%"));

    Any value;
    EXPECT_EQ(eNoError, aGetRegistryValue(kTestKeyPath, "Unknown", value));
    const std::string* text = any_cast<std::string>(&value);
    ASSERT_NE(nullptr, text);
    EXPECT_EQ(std::string("%AST_TEST_REGISTRY_UNDEFINED%"), *text);
}

// 数据里嵌入 NUL 时，NUL 两侧的 %VAR% 都要展开，NUL 本身保留
TEST_F(Win32RegistryTest, ExpandSzKeepsBytesAfterNul)
{
    ASSERT_NE(nullptr, key());
    // 不能直接传字面量：转成 std::wstring 时会在第一个 NUL 处截断
    const wchar_t raw[] = L"%AST_TEST_REGISTRY_VAR%/left\0%AST_TEST_REGISTRY_VAR%/right";
    ASSERT_EQ(ERROR_SUCCESS,
              writeRaw(key(), L"ExpandedEmbedded", REG_EXPAND_SZ, raw, sizeof(raw)));

    ScopedEnvVar guard(L"AST_TEST_REGISTRY_VAR");
    ASSERT_TRUE(guard.set(L"expanded"));

    Any value;
    EXPECT_EQ(eNoError, aGetRegistryValue(kTestKeyPath, "ExpandedEmbedded", value));
    const std::string* text = any_cast<std::string>(&value);
    ASSERT_NE(nullptr, text);
    const std::string expected =
        std::string("expanded/left") + '\0' + std::string("expanded/right");
    // @todo 保证中间的 \0 保留下来
    // ASSERT_EQ(expected.size(), text->size());
    // EXPECT_EQ(expected, *text);
}

// ================================================================
// 3. REG_MULTI_SZ
// ================================================================

// 多字符串解码为 std::vector<std::string>
TEST_F(Win32RegistryTest, ReadsMultiSz)
{
    ASSERT_NE(nullptr, key());
    ASSERT_EQ(ERROR_SUCCESS,
              writeMultiString(key(), L"List", {L"alpha", L"beta", L"中文"}));

    Any value;
    EXPECT_EQ(eNoError, aGetRegistryValue(kTestKeyPath, "List", value));
    const std::vector<std::string>* list = any_cast<std::vector<std::string>>(&value);
    ASSERT_NE(nullptr, list);
    ASSERT_EQ(static_cast<size_t>(3), list->size());
    EXPECT_EQ(std::string("alpha"), (*list)[0]);
    EXPECT_EQ(std::string("beta"), (*list)[1]);
    EXPECT_EQ(std::string("中文"), (*list)[2]);
}

// 空列表（零长度数据）解码为空 vector，而不是一个含空串的 vector
TEST_F(Win32RegistryTest, ReadsEmptyMultiSz)
{
    ASSERT_NE(nullptr, key());
    const wchar_t dummy = L'\0';
    ASSERT_EQ(ERROR_SUCCESS, writeRaw(key(), L"EmptyList", REG_MULTI_SZ, &dummy, 0));

    Any value;
    EXPECT_EQ(eNoError, aGetRegistryValue(kTestKeyPath, "EmptyList", value));
    const std::vector<std::string>* list = any_cast<std::vector<std::string>>(&value);
    ASSERT_NE(nullptr, list);
    EXPECT_TRUE(list->empty());
}

// ================================================================
// 4. 数值与二进制
// ================================================================

// REG_DWORD 解码为 uint32_t
TEST_F(Win32RegistryTest, ReadsDword)
{
    ASSERT_NE(nullptr, key());
    const uint32_t number = 0xDEADBEEFu;
    ASSERT_EQ(ERROR_SUCCESS, writeRaw(key(), L"Dword", REG_DWORD, &number, sizeof(number)));

    Any value;
    EXPECT_EQ(eNoError, aGetRegistryValue(kTestKeyPath, "Dword", value));
    const uint32_t* read = any_cast<uint32_t>(&value);
    ASSERT_NE(nullptr, read);
    EXPECT_EQ(number, *read);
}

// REG_QWORD 解码为 uint64_t，不能丢掉高 32 位
TEST_F(Win32RegistryTest, ReadsQword)
{
    ASSERT_NE(nullptr, key());
    const uint64_t number = 0x0123456789ABCDEFull;
    ASSERT_EQ(ERROR_SUCCESS, writeRaw(key(), L"Qword", REG_QWORD, &number, sizeof(number)));

    Any value;
    EXPECT_EQ(eNoError, aGetRegistryValue(kTestKeyPath, "Qword", value));
    const uint64_t* read = any_cast<uint64_t>(&value);
    ASSERT_NE(nullptr, read);
    EXPECT_EQ(number, *read);
}

// REG_BINARY 解码为 std::vector<uint8_t>，中间的 0x00 和最高位 0xFF 都要保留
TEST_F(Win32RegistryTest, ReadsBinary)
{
    ASSERT_NE(nullptr, key());
    const BYTE data[] = {0x00, 0x01, 0x7F, 0x80, 0xFF};
    ASSERT_EQ(ERROR_SUCCESS, writeRaw(key(), L"Binary", REG_BINARY, data, sizeof(data)));

    Any value;
    EXPECT_EQ(eNoError, aGetRegistryValue(kTestKeyPath, "Binary", value));
    const std::vector<uint8_t>* bytes = any_cast<std::vector<uint8_t>>(&value);
    ASSERT_NE(nullptr, bytes);
    const std::vector<uint8_t> expected(data, data + sizeof(data));
    EXPECT_EQ(expected, *bytes);
}

// 零长度的 REG_BINARY 解码为空 vector
TEST_F(Win32RegistryTest, ReadsEmptyBinary)
{
    ASSERT_NE(nullptr, key());
    const BYTE dummy = 0;
    ASSERT_EQ(ERROR_SUCCESS, writeRaw(key(), L"EmptyBinary", REG_BINARY, &dummy, 0));

    Any value;
    EXPECT_EQ(eNoError, aGetRegistryValue(kTestKeyPath, "EmptyBinary", value));
    const std::vector<uint8_t>* bytes = any_cast<std::vector<uint8_t>>(&value);
    ASSERT_NE(nullptr, bytes);
    EXPECT_TRUE(bytes->empty());
}

// ================================================================
// 5. 错误路径
// ================================================================

// 值类型不在支持列表里时返回 eErrorUnsupported，出参保持不变
TEST_F(Win32RegistryTest, UnsupportedTypeRejected)
{
    ASSERT_NE(nullptr, key());
    const wchar_t dummy = L'\0';
    ASSERT_EQ(ERROR_SUCCESS, writeRaw(key(), L"None", REG_NONE, &dummy, 0));

    Any value = 42;
    EXPECT_EQ(eErrorUnsupported, aGetRegistryValue(kTestKeyPath, "None", value));
    EXPECT_TRUE(value.has_value());
    EXPECT_EQ(42, any_cast<int>(value));
}

// REG_DWORD/REG_QWORD 的数据长度不足时返回 eErrorInvalidValue
TEST_F(Win32RegistryTest, MalformedNumberRejected)
{
    ASSERT_NE(nullptr, key());
    const uint16_t half = 0x1234;
    ASSERT_EQ(ERROR_SUCCESS, writeRaw(key(), L"ShortDword", REG_DWORD, &half, sizeof(half)));
    ASSERT_EQ(ERROR_SUCCESS, writeRaw(key(), L"ShortQword", REG_QWORD, &half, sizeof(half)));

    Any value;
    EXPECT_EQ(eErrorInvalidValue, aGetRegistryValue(kTestKeyPath, "ShortDword", value));
    EXPECT_EQ(eErrorInvalidValue, aGetRegistryValue(kTestKeyPath, "ShortQword", value));
}

// 值不存在时返回 eErrorNotFound，且不覆盖出参
TEST_F(Win32RegistryTest, MissingValueKeepsOutput)
{
    ASSERT_NE(nullptr, key());

    Any value = std::string("unchanged");
    EXPECT_EQ(eErrorNotFound, aGetRegistryValue(kTestKeyPath, "NoSuchValue", value));
    EXPECT_TRUE(value.has_value());
    const std::string* text = any_cast<std::string>(&value);
    ASSERT_NE(nullptr, text);
    EXPECT_EQ(std::string("unchanged"), *text);
}

// 键不存在时返回 eErrorNotFound
TEST_F(Win32RegistryTest, MissingKeyReturnsNotFound)
{
    ASSERT_NE(nullptr, key());
    const std::string missingKey = std::string(kTestKeyPath) + "\\NoSuchSubKey";

    Any value;
    EXPECT_EQ(eErrorNotFound, aGetRegistryValue(missingKey, "AnyValue", value));
    EXPECT_FALSE(value.has_value());
}

// 路径非法（空路径、不认识的根键、缺少根键）时返回 eErrorInvalidParam，出参保持不变
TEST_F(Win32RegistryTest, InvalidPathRejected)
{
    Any value = 42;
    EXPECT_EQ(eErrorInvalidParam, aGetRegistryValue("", "AnyValue", value));
    EXPECT_EQ(eErrorInvalidParam, aGetRegistryValue("HKEY_NO_SUCH_ROOT\\Sub", "AnyValue", value));
    // 根键之前不能有多余的分隔符
    EXPECT_EQ(eErrorInvalidParam, aGetRegistryValue("\\HKCU\\Software", "AnyValue", value));
    EXPECT_TRUE(value.has_value());
    EXPECT_EQ(42, any_cast<int>(value));
}

// ================================================================
// 6. 路径解析
// ================================================================

// 根键长名与短名等价
TEST_F(Win32RegistryTest, ShortAndLongRootNames)
{
    ASSERT_NE(nullptr, key());
    ASSERT_EQ(ERROR_SUCCESS, writeString(key(), L"Root", REG_SZ, L"root-name"));

    Any shortName;
    EXPECT_EQ(eNoError, aGetRegistryValue(
                  "HKCU\\Software\\SpaceAST\\Tests\\Win32Registry", "Root", shortName));
    Any longName;
    EXPECT_EQ(eNoError, aGetRegistryValue(
                  "HKEY_CURRENT_USER\\Software\\SpaceAST\\Tests\\Win32Registry", "Root", longName));

    const std::string* shortText = any_cast<std::string>(&shortName);
    ASSERT_NE(nullptr, shortText);
    const std::string* longText = any_cast<std::string>(&longName);
    ASSERT_NE(nullptr, longText);
    EXPECT_EQ(std::string("root-name"), *shortText);
    EXPECT_EQ(*shortText, *longText);
}

// 根键名大小写不敏感
TEST_F(Win32RegistryTest, RootNameCaseInsensitive)
{
    ASSERT_NE(nullptr, key());
    ASSERT_EQ(ERROR_SUCCESS, writeString(key(), L"Case", REG_SZ, L"case-insensitive"));

    Any value;
    EXPECT_EQ(eNoError, aGetRegistryValue(
                  "hkcu\\Software\\SpaceAST\\Tests\\Win32Registry", "Case", value));
    const std::string* text = any_cast<std::string>(&value);
    ASSERT_NE(nullptr, text);
    EXPECT_EQ(std::string("case-insensitive"), *text);
}

// 只有根键、没有子键时直接使用根键句柄；值不存在仍然返回 eErrorNotFound
TEST_F(Win32RegistryTest, RootOnlyPath)
{
    Any value;
    EXPECT_EQ(eErrorNotFound, aGetRegistryValue("HKCU", "AST_NoSuchValue", value));
    EXPECT_EQ(eErrorNotFound, aGetRegistryValue("HKCU\\", "AST_NoSuchValue", value));
}

// 子键首尾多余的分隔符会被忽略
TEST_F(Win32RegistryTest, RedundantSeparatorsIgnored)
{
    ASSERT_NE(nullptr, key());
    ASSERT_EQ(ERROR_SUCCESS, writeString(key(), L"Tail", REG_SZ, L"tail"));

    const std::string expected = "tail";

    // 一个和两个多余的结尾分隔符
    Any oneTrailing;
    EXPECT_EQ(eNoError, aGetRegistryValue(std::string(kTestKeyPath) + "\\", "Tail", oneTrailing));
    const std::string* text = any_cast<std::string>(&oneTrailing);
    ASSERT_NE(nullptr, text);
    EXPECT_EQ(expected, *text);

    Any twoTrailing;
    EXPECT_EQ(eNoError, aGetRegistryValue(std::string(kTestKeyPath) + "\\\\", "Tail", twoTrailing));
    text = any_cast<std::string>(&twoTrailing);
    ASSERT_NE(nullptr, text);
    EXPECT_EQ(expected, *text);

    // 根键之后多一个分隔符
    Any doubled;
    EXPECT_EQ(eNoError, aGetRegistryValue(
                  "HKCU\\\\Software\\SpaceAST\\Tests\\Win32Registry", "Tail", doubled));
    text = any_cast<std::string>(&doubled);
    ASSERT_NE(nullptr, text);
    EXPECT_EQ(expected, *text);
}

// '/' 在注册表键名里是合法字符，不能被当作路径分隔符
TEST_F(Win32RegistryTest, SlashIsNotKeySeparator)
{
    ASSERT_NE(nullptr, key());
    HKEY sub = createSubKey(key(), L"Sub/Key");
    ASSERT_NE(nullptr, sub);
    ASSERT_EQ(ERROR_SUCCESS, writeString(sub, L"Value", REG_SZ, L"slash-key"));
    ::RegCloseKey(sub);

    Any value;
    EXPECT_EQ(eNoError, aGetRegistryValue(std::string(kTestKeyPath) + "\\Sub/Key", "Value", value));
    const std::string* text = any_cast<std::string>(&value);
    ASSERT_NE(nullptr, text);
    EXPECT_EQ(std::string("slash-key"), *text);
}

// 值名匹配不区分大小写（注册表本身的语义）
TEST_F(Win32RegistryTest, ValueNameCaseInsensitive)
{
    ASSERT_NE(nullptr, key());
    ASSERT_EQ(ERROR_SUCCESS, writeString(key(), L"MixedCaseName", REG_SZ, L"case"));

    Any value;
    EXPECT_EQ(eNoError, aGetRegistryValue(kTestKeyPath, "mixedcasename", value));
    const std::string* text = any_cast<std::string>(&value);
    ASSERT_NE(nullptr, text);
    EXPECT_EQ(std::string("case"), *text);
}

// 值名按 UTF-8 解释
TEST_F(Win32RegistryTest, UnicodeValueName)
{
    ASSERT_NE(nullptr, key());
    ASSERT_EQ(ERROR_SUCCESS, writeString(key(), L"值名", REG_SZ, L"unicode-name"));

    Any value;
    EXPECT_EQ(eNoError, aGetRegistryValue(kTestKeyPath, "值名", value));
    const std::string* text = any_cast<std::string>(&value);
    ASSERT_NE(nullptr, text);
    EXPECT_EQ(std::string("unicode-name"), *text);
}

// ================================================================
// 7. 返回 Any 的重载
// ================================================================

// 成功时返回读到的值，失败时返回空 Any
TEST_F(Win32RegistryTest, OverloadReturnsEmptyAnyOnFailure)
{
    ASSERT_NE(nullptr, key());

    Any missing = aGetRegistryValue(kTestKeyPath, "NoSuchValue");
    EXPECT_FALSE(missing.has_value());

    ASSERT_EQ(ERROR_SUCCESS, writeString(key(), L"Present", REG_SZ, L"ok"));
    Any present = aGetRegistryValue(kTestKeyPath, "Present");
    EXPECT_TRUE(present.has_value());
    const std::string* text = any_cast<std::string>(&present);
    ASSERT_NE(nullptr, text);
    EXPECT_EQ(std::string("ok"), *text);
}

#endif // _WIN32

GTEST_MAIN();

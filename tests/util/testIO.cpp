#include "ast/AstTestMacro.h"
#include "ast/IO.hpp"
#include "ast/PosixExt.hpp"
#include "ast/RunTime.hpp"
#include <clocale>
#include <cstdarg>
#include <cstring>
#include <string>

#ifdef _WIN32
#include <Windows.h>
#endif

AST_USING_NAMESPACE

void testPrintf()
{
    std::printf("----------------------\n");
    std::printf("std::printf:\n");
    std::wprintf(L"%s", L"😊😀\n");
    std::printf("%s", u8"😊😀\n");
    std::printf("%s", u8"中文utf8\n");
    std::fprintf(stdout, "%s", u8"中文utf8\n");
    std::printf("%s", "中文gbk\n");
    std::printf("%s", u8"محتوى عربي\n");

    std::printf("----------------------\n");
    std::printf("posix printf:\n");
    posix::printf("%s", u8"😊😀 ast\n");
    posix::printf("%s", u8"中文utf8 ast\n");
    posix::fprintf(stdout, "%s", u8"中文utf8 ast\n");
    posix::printf("%s", u8"محتوى عربي\n");
    std::printf("----------------------\n");
}

TEST(IO, printf)
{
    testPrintf();
    for(auto locale: {".UTF-8", "", "C"})
    {
        setlocale(LC_ALL, locale);
        auto currentLocale = std::setlocale(LC_ALL, nullptr);
        std::printf("Locale name: %s\n", currentLocale);
        testPrintf();
    }

    #ifdef _WIN32
    {
        // 在Windows平台上设置控制台和标准库编码为UTF-8
        // 设置控制台I/O编码为UTF-8
        SetConsoleOutputCP(CP_UTF8);
        SetConsoleCP(CP_UTF8);
        testPrintf();
    }
     #endif

}

TEST(IO, getFilePath)
{
    {
        std::string datadir = aTestGetConfigValue("LSK_FILE").toString();
        FILE* file = posix::fopen(datadir.c_str(), "r");
        EXPECT_TRUE(file != nullptr);

        std::string filepath;
        auto rc = aGetFilePath(file, filepath);
        std::printf("filepath: %s\n", filepath.c_str());
        EXPECT_EQ(rc, eNoError);
        EXPECT_FALSE(filepath.empty());
        FILE* file2 = posix::fopen(filepath.c_str(), "r");
        EXPECT_TRUE(file2 != nullptr);
    }
    {
        std::string filepath;
        auto rc = aGetFilePath(stdin, filepath);
        std::printf("rc: %d\n", rc);
        std::printf("stdin filepath: %s\n", filepath.c_str());
    }
    {
        std::string filepath;
        auto rc = aGetFilePath(stdout, filepath);
        std::printf("rc: %d\n", rc);
        std::printf("stdout filepath: %s\n", filepath.c_str());
    }
}


TEST(IO, vsnprintfSufficientBuffer)
{
    // 缓冲区足够时，返回实际写入的字符数，格式化结果与标准库一致
    char buffer[64];
    std::memset(buffer, 'X', sizeof(buffer));
    int result = posix::snprintf(buffer, sizeof(buffer), "%s %d", "hello", 42);
    EXPECT_EQ(result, 8);
    EXPECT_STREQ(buffer, "hello 42");
}

TEST(IO, vsnprintfTruncated)
{
    // 缓冲区不足时，返回格式化完整字符串所需的长度（C99语义），
    // 而非MSVC遗留接口 _vsnprintf_l 的 -1；同时写入前 size-1 个字符并终止
    char buffer[6];
    std::memset(buffer, 'X', sizeof(buffer));
    int result = posix::snprintf(buffer, sizeof(buffer), "%s %d", "hello", 42);
    EXPECT_EQ(result, 8);
    EXPECT_EQ(std::strlen(buffer), 5u);
    EXPECT_STREQ(buffer, "hello");
}

TEST(IO, vsnprintfSingleByteBuffer)
{
    // 缓冲区只能容纳终止符时，仍返回所需长度并写入 '\0'
    char buffer[1];
    buffer[0] = 'X';
    int result = posix::snprintf(buffer, 1, "%s", "abcdef");
    EXPECT_EQ(result, 6);
    EXPECT_EQ(buffer[0], '\0');
}

TEST(IO, vsnprintfNullBuffer)
{
    // 缓冲区为空时只查询所需长度，不做任何写入
    {
        int result = posix::snprintf(nullptr, 0, "%s", "abcdef");
        EXPECT_EQ(result, 6);
    }
    {
        char buffer[64];
        int result = posix::snprintf(buffer, 0, "%s", "abcdef");
        EXPECT_EQ(result, 6);
    }
    {
        int result = posix::snprintf(nullptr, 100, "%s", "abcdef");
        EXPECT_EQ(result, 6);
    }
}

TEST(IO, vsnprintfExactFit)
{
    // 缓冲区刚好容纳内容与终止符：原样写入并终止
    char buffer[7];
    std::memset(buffer, 'X', sizeof(buffer));
    int result = posix::snprintf(buffer, sizeof(buffer), "%s", "abcdef");
    EXPECT_EQ(result, 6);
    EXPECT_STREQ(buffer, "abcdef");
}

TEST(IO, vsnprintfMissingOnlyTerminator)
{
    // 缓冲区大小恰好等于输出长度、没有终止符的空间，同样属于截断：
    // 必须返回所需长度（6）并终止缓冲区，不能报告成功而留下未终止的缓冲区
    char buffer[6];
    std::memset(buffer, 'X', sizeof(buffer));
    int result = posix::snprintf(buffer, sizeof(buffer), "%s", "abcdef");
    EXPECT_EQ(result, 6);
    EXPECT_EQ(std::strlen(buffer), 5u);
    EXPECT_STREQ(buffer, "abcde");
}

TEST(IO, vsnprintfUtf8)
{
    // 按UTF-8编码输出多字节字符，返回值是字节数
    const char* text = u8"中文utf8";
    char buffer[64];
    int result = posix::snprintf(buffer, sizeof(buffer), "%s", text);
    EXPECT_EQ(result, static_cast<int>(std::strlen(text)));
    EXPECT_STREQ(buffer, text);
}

TEST(IO, vsnprintfRetryWithNeededSize)
{
    // 典型的C99用法：按上次返回的所需长度重新分配缓冲区即可得到完整结果
    char truncated[6];
    int needed = posix::snprintf(truncated, sizeof(truncated), "%s %d", "hello", 42);
    EXPECT_EQ(needed, 8);

    std::string buffer(static_cast<size_t>(needed) + 1, '\0');
    int result = posix::snprintf(&buffer[0], buffer.size(), "%s %d", "hello", 42);
    EXPECT_EQ(result, needed);
    EXPECT_EQ(buffer.c_str(), std::string("hello 42"));
}

TEST(IO, strformatReportsError)
{
    std::string result;

    // 正常格式化：返回eNoError并写入结果
    EXPECT_EQ(posix::strformat(result, "%s %d", "abc", 42), eNoError);
    EXPECT_EQ(result, "abc 42");

    // 输出为空串：同样成功，借此与格式化失败区分开
    EXPECT_EQ(posix::strformat(result, "%s", ""), eNoError);
    EXPECT_TRUE(result.empty());

    // 输入参数为空
    result = "keep";
    EXPECT_NE(posix::strformat(result, nullptr), eNoError);
    EXPECT_EQ(result, "keep");
}

TEST(IO, strformatKeepsCompatibleOverload)
{
    // 保留的返回std::string的重载：正常内容不受影响
    EXPECT_EQ(posix::strformat("%s %d", "abc", 42), std::string("abc 42"));
    // 空输出与格式化失败在该重载上都表现为空串
    EXPECT_TRUE(posix::strformat("%s", "").empty());
    EXPECT_TRUE(posix::strformat(nullptr).empty());
}

TEST(IO, fputsWritesEmbeddedNul)
{
    // 带长度写入：内容中的'\0'不应截断输出
    const std::string path = "temp_test_fputs_nul.bin";
    const std::string text("a\0b", 3);

    FILE* file = std::fopen(path.c_str(), "wb");
    ASSERT_TRUE(file != nullptr);
    int written = posix::fputs(StringView(text), file);
    std::fclose(file);
    EXPECT_EQ(written, 3);

    FILE* input = std::fopen(path.c_str(), "rb");
    ASSERT_TRUE(input != nullptr);
    char buffer[8] = {};
    size_t read = std::fread(buffer, 1, sizeof(buffer), input);
    std::fclose(input);
    std::remove(path.c_str());

    EXPECT_EQ(read, 3u);
    EXPECT_EQ(std::string(buffer, read), text);
}

GTEST_MAIN();


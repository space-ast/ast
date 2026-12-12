///
/// @file      ParseFormat.cpp
/// @brief     ~
/// @details   ~
/// @author    axel
/// @date      2025-12-10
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
/// 软件按"现有状态"提供，无任何明示或暗示的担保条件。
/// 除非法律要求或书面同意，作者与贡献者不承担任何责任。
/// 使用本软件所产生的风险，需由您自行承担。

#include "ParseFormat.hpp"
#include "AstUtil/Color.hpp"
#include "AstUtil/String.hpp"
#include "AstUtil/Escape.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cctype>
#include <algorithm>
#include <sstream>
#include <string>
#include <iomanip>
#include <climits>
#include <cmath>

#ifdef AST_WITH_FMT
#ifdef __GNUC__
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Weffc++"
#endif
#include <fmt/format.h>
#ifdef __GNUC__
#pragma GCC diagnostic pop
#endif
#endif

#ifdef AST_WITH_ABSEIL
#include "absl/strings/charconv.h"
#endif

#ifdef A_CXX17
#   include <charconv>
#endif


AST_NAMESPACE_BEGIN

namespace{

errc_t checkValid(const char* data, size_t size, const char* pos)
{
    // 如果位置停留于开头，说明转换失败
    if(pos == data)
        return eErrorParse;
    // 严格解析：数值之后只允许空白字符
    const char* end = data + size;
    for (; pos != end; ++pos)
    {
        if (!std::isspace(static_cast<unsigned char>(*pos)))
        {
            return eErrorParse;
        }
    }
    return eNoError;
}

}

errc_t aParseBool(StringView str, bool& value)
{
    if (str.empty())
    {
        return eErrorNullInput;
    }

    if (aEqualsIgnoreCase(str, "true") || aEqualsIgnoreCase(str, "yes") || aEqualsIgnoreCase(str, "enable") || (str == "1"))
    {
        value = true;
        return eNoError;
    }
    else if (aEqualsIgnoreCase(str, "false") || aEqualsIgnoreCase(str, "no") || aEqualsIgnoreCase(str, "disable") || (str == "0"))
    {
        value = false;
        return eNoError;
    }
    
    return eErrorParse;
}


errc_t aParseInt(StringView str, int& value)
{
    /*
    * @note
    * 根据benchmark结果（见bmParse.cpp）
    * c++17 的 from_chars 性能最好
    * libc 的 strtol 性能其次
    */

    #ifdef A_CXX17
    return _aParseInt_FromChars(str, value);
    #else
    return _aParseInt_LibC_3(str, value);
    #endif
}

errc_t _aParseInt_LibC_1(StringView sv, int& value)
{
    if (sv.empty())
    {
        return eErrorNullInput;
    }
    // sv = aStripAsciiWhitespace(sv);

    // @fixme: 如果StringView 是取了字符串中的一段，可能会有问题，所以在这里先转换为string
    // @todo: 这里的效率有待提升
    std::string str(sv);
    
    // 使用标准库函数strtol进行转换
    char* endptr = nullptr;
    long result = std::strtol(str.data(), &endptr, 10);

    // 检查是否超出int范围
    if (result < INT_MIN || result > INT_MAX)
    {
        return eErrorInvalidParam;
    }

    value = static_cast<int>(result);

    // 检查转换是否成功
    return checkValid(str.data(), str.size(), endptr);
}

errc_t _aParseInt_LibC_2(StringView sv, int& value)
{
    // sv = aStripAsciiWhitespace(sv);
    value = std::atoi(sv.data());
    return 0;
}

errc_t _aParseInt_LibC_3(StringView sv, int &value)
{
    if (sv.empty())
    {
        return eErrorNullInput;
    }

    char buf[32];
    char* p;
    if(sv.size() < sizeof(buf))
    {
        p = buf;
        std::memcpy(buf, sv.data(), sv.size());
        buf[sv.size()] = '\0';
    }else{
        /*!
        @bug 如果输入的字符串很长很长，可能会导致栈溢出
        */
        p = (char*)alloca(sv.size() + 1);
        std::memcpy(p, sv.data(), sv.size());
        p[sv.size()] = '\0';
    }
    
    // 使用标准库函数strtol进行转换
    char* endptr = nullptr;
    long result = std::strtol(p, &endptr, 10);

    // 检查是否超出int范围
    if (result < INT_MIN || result > INT_MAX)
    {
        return eErrorInvalidParam;
    }

    value = static_cast<int>(result);

    // 检查转换是否成功
    return checkValid(p, sv.size(), endptr);
}

#ifdef A_CXX17
errc_t _aParseInt_FromChars(StringView str, int &value)
{
    // 严格解析：去除首尾空白后必须整体为整数
    str = aStripAsciiWhitespace(str);
    auto result = std::from_chars(str.data(), str.data() + str.size(), value);
    if (result.ec != std::errc() || result.ptr != str.data() + str.size())
    {
        return eErrorParse;
    }
    return eNoError;
}
#endif

errc_t _aParseInt_Simple(StringView str, int& value)
{
    if (str.empty()) {
        return eErrorParse;
    }
    
    const char* p = str.data();
    const char* end = p + str.size();
    
    bool negative = false;
    int result = 0;
    
    // 跳过前导空格
    while (p < end && (*p == ' ' || *p == '\t')) {
        ++p;
    }
    
    // 处理符号
    if (*p == '-') {
        negative = true;
        ++p;
    } else if (*p == '+') {
        ++p;
    }

    if (p >= end || !(*p >= '0' && *p <= '9')) {
        return eErrorParse;
    }else{
        // 解析数字
        do {
            // 检查溢出
            if (result > (INT_MAX - (*p - '0')) / 10) {
                return eErrorParse;
            }
            result = result * 10 + (*p - '0');
            ++p;
        } while (p < end && *p >= '0' && *p <= '9');
    }

    
    // 检查是否有无效字符（如果需要）
    while (p < end && (*p == ' ' || *p == '\t')) {
        ++p;
    }

    if (p != end) {
        return eErrorParse;
    }
    

    value = negative ? -result : result;
    return eNoError;
}

errc_t _aParseInt_StringStream(StringView str, int &value)
{
    std::istringstream iss(str.data());
    iss >> value;
    return eNoError;
}

errc_t _aParseInt_Scanf(StringView str, int &value)
{
    int result = 0;
    // #pragma warning(suppress: 4996)
    int ret = std::sscanf(str.data(), "%d", &result);
    if (ret != 1)
    {
        return eErrorParse;
    }
    value = result;
    return eNoError;
}

errc_t aParseDouble(StringView str, double& value)
{
    /*
    * @note
    * 根据benchmark结果（见bmParse.cpp）
    * c++17 的 from_chars 性能最好
    * libc 的 strtod 性能其次
    */
    #ifdef A_CXX17
    return _aParseDouble_FromChars(str, value);
    #else
    return _aParseDouble_LibC_3(str, value);
    #endif
}

errc_t aParseFortranDouble(StringView sv, double &value)
{
    return _aParseFortranDouble_2(sv, value);
}

errc_t _aParseFortranDouble_1(StringView sv, double& value)
{
    std::string s(sv);
    // 将 'D' 或 'd' 替换为 'e'（科学计数法标准标识符）
    for (char& c : s) {
        if (c == 'D' || c == 'd') 
            c = 'e';
    }
    return aParseDouble(s, value);
}

errc_t _aParseFortranDouble_2(StringView sv, double& value)
{
    char buf[32];
    char* p = buf;
    if(sv.size() > sizeof(buf)){
        p = (char*)alloca(sv.size());
    }
    // 将 'D' 或 'd' 替换为 'e'（科学计数法标准标识符）
    for (size_t i = 0; i < sv.size(); ++i) {
        if (sv[i] == 'D' || sv[i] == 'd') 
            p[i] = 'e';
        else
            p[i] = sv[i];
    }
    return aParseDouble(StringView{p, sv.size()}, value);
}

errc_t _aParseDouble_LibC_1(StringView sv, double& value)
{
    if (sv.empty())
    {
        return eErrorNullInput;
    }
    //sv = aStripAsciiWhitespace(sv);

    // @fixme: 如果StringView 是取了字符串中的一段，可能会有问题，所以在这里先转换为string
    // @todo: 这里的效率有待提升
    std::string str(sv);

    // 使用标准库函数strtod进行转换
    char* endptr = nullptr;
    value = std::strtod(str.data(), &endptr);

    return checkValid(str.data(), str.size(), endptr);
}


errc_t _aParseDouble_LibC_3(StringView sv, double& value)
{
    if (sv.empty())
    {
        return eErrorNullInput;
    }

    char buf[32];
    char* p;
    if(sv.size() < sizeof(buf))
    {
        p = buf;
        std::memcpy(buf, sv.data(), sv.size());
        buf[sv.size()] = '\0';
    }else{
        p = (char*)alloca(sv.size() + 1);
        std::memcpy(p, sv.data(), sv.size());
        p[sv.size()] = '\0';
    }

    // 使用标准库函数strtod进行转换
    char* endptr = nullptr;
    value = std::strtod(p, &endptr);

    return checkValid(p, sv.size(), endptr);
}


errc_t _aParseDouble_LibC_2(StringView sv, double& value)
{
    // sv = aStripAsciiWhitespace(sv);
    value = std::atof(sv.data());
    return 0;
}

#ifdef A_CXX17
errc_t _aParseDouble_FromChars(StringView str, double &value)
{
    // 严格解析：去除首尾空白后必须整体为浮点数
    str = aStripAsciiWhitespace(str);
    auto result = std::from_chars(str.data(), str.data() + str.size(), value);
    if (result.ec != std::errc() || result.ptr != str.data() + str.size())
    {
        return eErrorParse;
    }
    return eNoError;
}

#endif

#ifdef AST_WITH_ABSEIL
errc_t _aParseDouble_FromChars_Abseil(StringView str, double &value)
{
    // 严格解析：去除首尾空白后必须整体为浮点数
    str = aStripAsciiWhitespace(str);
    auto result = absl::from_chars(str.data(), str.data() + str.size(), value);
    if (result.ec != std::errc() || result.ptr != str.data() + str.size())
    {
        return eErrorParse;
    }
    return eNoError;
}
#endif

errc_t _aParseDouble_StringStream(StringView str, double &value)
{
    std::istringstream iss(str.data());
    iss >> value;
    return eNoError;
}

errc_t _aParseDouble_Scanf(StringView str, double &value)
{
    double result = 0.0;
    // #pragma warning(suppress: 4996)
    int ret = std::sscanf(str.data(), "%lf", &result);
    if (ret != 1)
    {
        return eErrorParse;
    }
    value = result;
    return eNoError;
}

errc_t aParseColor(StringView str, Color& value)
{
    if (str.empty() || !str.data())
    {
        return eErrorNullInput;
    }

    // 支持RGB和RGBA格式：#RRGGBB 或 #RRGGBBAA
    if (str.size() == 7 && str[0] == '#')
    {
        // RGB格式
        uint32_t rgb = 0;
        char* endptr = nullptr;
        rgb = std::strtoul(str.data() + 1, &endptr, 16);
        if (endptr != str.data() + 7)
        {
            return eErrorParse;
        }
        // 设置透明度为255
        value = Color((rgb << 8) | 0xFF);
        return eNoError;
    }
    else if (str.size() == 9 && str[0] == '#')
    {
        // RGBA格式
        uint32_t rgba = 0;
        char* endptr = nullptr;
        rgba = std::strtoul(str.data() + 1, &endptr, 16);
        if (endptr != str.data() + 9)
        {
            return eErrorParse;
        }
        value = Color(rgba);
        return eNoError;
    }

    return eErrorParse;
}

void aFormatBool(bool value, std::string &str)
{
    str = value ? "true" : "false";
}

errc_t aFormatInt(int value, std::string& str)
{
    char int_buffer[32];
    int len = std::snprintf(int_buffer, sizeof(int_buffer), "%d", value);
    if (len < 0 || len >= static_cast<int>(sizeof(int_buffer)))
    {
        return eErrorInvalidParam;
    }

    str = std::string(int_buffer, len);
    return eNoError;
}


errc_t aFormatDouble_Printf(double value, std::string& str, int precision)
{
    char double_buffer[32];
    int len;
    if (precision < 0)
    {
        len = std::snprintf(double_buffer, sizeof(double_buffer), "%g", value);
    }else{
        len = std::snprintf(double_buffer, sizeof(double_buffer), "%.*f", precision, value);
    }

    if (len < 0 || len >= static_cast<int>(sizeof(double_buffer)))
    {
        return eErrorInvalidParam;
    }

    str = std::string(double_buffer, len);
    return eNoError;
}

#ifdef AST_WITH_FMT
errc_t aFormatDouble_Fmt(double value, std::string& str, int precision)
{
    if (precision < 0)
    {
        str = fmt::format("{:#}", value);  // 加上#，保证一定有小数点
    }else{
        str = fmt::format("{:.{}f}", value, precision);
    }
    return eNoError;
}
#endif

errc_t aFormatDouble(double value, std::string& str, int precision)
{
    #ifdef AST_WITH_FMT
    return aFormatDouble_Fmt(value, str, precision);
    #else
    return aFormatDouble_Printf(value, str, precision);
    #endif
}



errc_t aFormatColor(Color value, std::string& str)
{
    char color_buffer[32];
    // 格式化为#RRGGBBAA
    int len = std::snprintf(color_buffer, sizeof(color_buffer), "#%08X", value.value());
    if (len < 0 || len >= static_cast<int>(sizeof(color_buffer)))
    {
        return eErrorInvalidParam;
    }

    str = std::string(color_buffer, len);
    return eNoError;
}


std::string aFormatBytes(uint64_t bytes)
{
    static const char* units[] = {"B", "KB", "MB", "GB", "TB"};
    double value = static_cast<double>(bytes);
    int unit = 0;
    while (value >= 1024.0 && unit < 4)
    {
        value /= 1024.0;
        ++unit;
    }
    char buf[64];
    if (unit == 0)
        snprintf(buf, sizeof(buf), "%llu B", static_cast<unsigned long long>(bytes));
    else
        snprintf(buf, sizeof(buf), "%.1f %s", value, units[unit]);
    return buf;
}

bool aIsInt(StringView str)
{
    const size_t size = str.size();
    if (size == 0)
    {
        return false;
    }

    // 可选的正负号
    size_t pos = 0;
    if (str[pos] == '+' || str[pos] == '-')
    {
        ++pos;
    }

    // 符号之后至少需要一个数字
    if (pos == size)
    {
        return false;
    }

    for (; pos < size; ++pos)
    {
        if (!std::isdigit(static_cast<unsigned char>(str[pos])))
        {
            return false;
        }
    }
    return true;
}

std::string toString(const std::vector<StringView>& strings)
{
    std::string result("[");
    for (int i = 0; i < strings.size(); ++i)
    {
        auto token = strings[i];
        if (i != 0) {
            result += ", ";
        }
        result.push_back('"');
        result.append(aCEscape(token));
        result.push_back('"');
    }
    result.append("]");
    return result;
}

AST_NAMESPACE_END

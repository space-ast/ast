///
/// @file      GMATCompat.cpp
/// @brief
/// @details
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

#include "GMATCompat.hpp"
#include "AstSim/Scenario.hpp"
#include "AstUtil/StringSplit.hpp"
#include "AstUtil/StringView.hpp"
#include "AstUtil/StringUtil.hpp"
#include "AstUtil/FileStream.hpp"
#include "AstUtil/ParseFormat.hpp"
#include "AstUtil/IO.hpp"

#include <iostream>

#define _AST_DEBUG_GMAT_SCRIPT_LOAD

AST_NAMESPACE_BEGIN


errc_t aRunGMATScriptFile(StringView filepath);
errc_t aRunGMATScript(StringView script);

errc_t aLoadGMATScriptStream(std::istream& is, Scenario& scenario)
{
    (void)scenario; 

    std::string line;
    while (std::getline(is, line))
    {
        // 去除首尾空白，以便跳过空行与注释行
        StringView statement = aStripAsciiWhitespace(line);

        // 空行
        if (statement.empty())
            continue;

        // GMAT 注释以 '%' 开始，整行跳过
        if (statement.front() == '%')
            continue;

        // 去除尾部分号
        if(statement.ends_with(';'))  
            statement.remove_suffix(1);

        std::vector<StringView> tokens = aStrSplit(statement, ByRepeatedWhitespace(), SkipEmpty());

        #ifdef _AST_DEBUG_GMAT_SCRIPT_LOAD
        posix::printf("GMAT Script Token: \n");
        posix::printf("  %s\n", toString(tokens).c_str());
        #endif
    }

    return eNoError;
}

errc_t aLoadGMATScriptFile(StringView filepath, Scenario& scenario)
{
    cxx::ifstream is{std::string(filepath)};
    if(!is.is_open())
        return eErrorNotFound;
    return aLoadGMATScriptStream(is, scenario);
}

errc_t aLoadGMATScript(StringView script, Scenario& scenario)
{
    std::stringstream ss{std::string(script)};
    return aLoadGMATScriptStream(ss, scenario);
}



AST_NAMESPACE_END

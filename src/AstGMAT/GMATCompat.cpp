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

#include "AstGMAT/GMATSpacecraft.hpp"
#include "AstGMAT/GMATPropagator.hpp"
#include "AstGMAT/GMATForceModel.hpp"
#include "AstGMAT/GMATOrbitView.hpp"

#include "AstSim/Scenario.hpp"
#include "AstSim/Spacecraft.hpp"

#include "AstUtil/StringSplit.hpp"
#include "AstUtil/StringView.hpp"
#include "AstUtil/StringUtil.hpp"
#include "AstUtil/FileStream.hpp"
#include "AstUtil/ParseFormat.hpp"
#include "AstUtil/IO.hpp"

#include <iostream>

#define _AST_DEBUG_GMAT_SCRIPT_LOAD

AST_NAMESPACE_BEGIN

namespace
{

/// 解析 Create 语句
errc_t parseStatementCreate(StringView statement, Object& scope)
{
    std::pair<StringView, StringView> createParams = aStrSplit(statement, ByRepeatedWhitespace());
    StringView objectType = aStripAsciiWhitespace(createParams.first);
    StringView objectName = aStripAsciiWhitespace(createParams.second);
    if(objectType.empty() || objectName.empty())
    {
        aError(_("Create 语句参数错误'"), (int)statement.size(), statement.data());
        return eErrorInvalidParam;
    }
    Object* object = aCreateGMATObject(objectType, objectName, &scope);
    if(!object)
    {
        aError(_("Create 语句创建对象失败'"), (int)statement.size(), statement.data());
        return eErrorInvalidParam;
    }
    return eNoError;
}

/// 解析 GMAT 语句
errc_t parseStatementGMAT(StringView statement, Object& scope)
{
    std::pair<StringView, StringView> gmatParams = aStrSplit(statement, '=');
    StringView leftexpr = aStripAsciiWhitespace(gmatParams.first);
    StringView rightexpr = aStripAsciiWhitespace(gmatParams.second);
    if(leftexpr.empty() || rightexpr.empty())
    {
        aError(_("GMAT 语句参数错误'"), (int)statement.size(), statement.data());
        return eErrorInvalidParam;
    }
    
    #ifdef _AST_DEBUG_GMAT_SCRIPT_LOAD
    std::printf("leftexpr : %.*s\n", (int)leftexpr.size(), leftexpr.data());
    std::printf("rightexpr: %.*s\n", (int)rightexpr.size(), rightexpr.data());
    #endif

    // @todo

    return eNoError;
}

/// 解析 BeginMissionSequence 语句
errc_t parseStatementBeginMissionSequence(StringView statement, Object& scope)
{
    // @todo
    return eNoError;
}

}

Object* aCreateGMATObject(StringView objectType, StringView objectName, Object* parentScope)
{
    if(objectType == "Spacecraft")
    {
        return aNewObject<GMATSpacecraft>(parentScope, objectName);
    }
    else if(objectType == "ForceModel")
    {
        return aNewObject<GMATForceModel>(parentScope, objectName);
    }
    else if(objectType == "Propagator")
    {
        return aNewObject<GMATPropagator>(parentScope, objectName);
    }
    else if(objectType == "OrbitView")
    {
        return aNewObject<GMATOrbitView>(parentScope, objectName);
    }
    return nullptr;
}

errc_t aRunGMATScriptFile(StringView filepath);
errc_t aRunGMATScript(StringView script);

errc_t aLoadGMATScriptStream(std::istream& is, Scenario& scenario)
{
    errc_t rc = eNoError;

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

        // 第一个关键词，如 Create、GMAT、BeginMissionSequence
        auto pos = statement.find_first_of(" \t\r\n");
        StringView keyword = statement.substr(0, pos);
        StringView rest = statement.substr(pos + 1);

        // 根据关键词进行逻辑派发
        if(keyword == "Create")
        {
            rc |= parseStatementCreate(rest, scenario);
        }
        else if(keyword == "GMAT")
        {
            rc |= parseStatementGMAT(rest, scenario);
        }
        else if(keyword == "BeginMissionSequence")
        {
            rc |= parseStatementBeginMissionSequence(rest, scenario);
        }
        else
        {
            // 其他关键词
        }

        if(rc)
        {
            aError(_("解析或执行 GMAT 脚本语句失败: '%.*s'"), (int)statement.size(), statement.data());
            return rc;
        }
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

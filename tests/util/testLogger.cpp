/// @file      testLogger.cpp
/// @brief     
/// @details   ~
/// @author    axel
/// @date      26.11.2025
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
 
 
#include "ast/AstTestMacro.h" 
#include "ast/Logger.hpp"

AST_USING_NAMESPACE


TEST(Logger, Warning)
{
    aWarning() << "message";
    aWarning("number: %d", 1);
}

TEST(Logger, NullFormat)
{
    // format为空时应使用空消息，不进入格式化流程
    MessageLogContext context("testLogger.cpp", __LINE__, "NullFormat");
    aLogMessage(ELogLevel::eInfo, context, nullptr);

    // 非空format仍按正常流程格式化
    aLogMessage(ELogLevel::eInfo, context, "%s %d", "hello", 7);
}

GTEST_MAIN()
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

namespace {

int gHandlerCallCount = 0;

void countingHandler(ELogLevel, const MessageLogContext&, const std::string&)
{
    ++gHandlerCallCount;
}

} // namespace

TEST(Logger, InstallNullHandlerRestoresDefault)
{
    MessageLogContext context("testLogger.cpp", __LINE__, "InstallNullHandler");
    const int base = gHandlerCallCount;

    // 安装自定义处理器后，日志交由它处理
    MessageHandler previous = aInstallMessageHandler(countingHandler);
    EXPECT_TRUE(previous != nullptr);   // 安装前是默认处理器
    aLogMessage(ELogLevel::eInfo, context, "%s", "first");
    EXPECT_EQ(gHandlerCallCount, base + 1);

    // 安装nullptr：返回当前处理器，并使日志回退到默认处理器，而不是关闭日志
    MessageHandler removed = aInstallMessageHandler(nullptr);
    EXPECT_EQ(removed, countingHandler);
    aLogMessage(ELogLevel::eInfo, context, "%s", "second");
    EXPECT_EQ(gHandlerCallCount, base + 1);   // 自定义处理器不再收到消息

    // 恢复默认处理器
    MessageHandler restored = aInstallMessageHandler(previous);
    EXPECT_EQ(restored, nullptr);
}

GTEST_MAIN()
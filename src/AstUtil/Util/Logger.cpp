/// @file      Logger.cpp
/// @brief     
/// @details   ~
/// @author    axel
/// @date      17.11.2025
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
 
#include "Logger.hpp"
#include "AstUtil/IO.hpp"
#include "AstUtil/Posix.hpp"
#include "AstUtil/PosixExt.hpp"       // for posix::vstrformat
#include "AstUtil/ColoredPrint.hpp"   // for cprintf / EColor
#include <stdarg.h>
#include <atomic>                       // for std::atomic

 
AST_NAMESPACE_BEGIN
 
 


namespace {

const char* aLevelTag(ELogLevel level) noexcept
{
	switch (level)
	{
	case ELogLevel::eDebug:    return aText("详情");
	case ELogLevel::eInfo:     return aText("提示");
	case ELogLevel::eWarning:  return aText("警告");
	case ELogLevel::eError:    return aText("错误");
	case ELogLevel::eCritical: return aText("严重");
	case ELogLevel::eFatal:    return aText("崩溃");
	default:                   return aText("日志");
	}
}

EColor aLevelColor(ELogLevel level) noexcept
{
	switch (level)
	{
	case ELogLevel::eDebug:    return eGray;      ///< 低调的调试
	case ELogLevel::eInfo:     return eCyan;      ///< 常规信息
	case ELogLevel::eWarning:  return eYellow;
	case ELogLevel::eError:    return eRed;
	case ELogLevel::eCritical: return eRed;
	case ELogLevel::eFatal:    return eRed;
	default:                   return eGray;
	}
}

void aDefaultMessageHandler(ELogLevel level, const MessageLogContext& context, const std::string& message)
{
	const char* file = context.file_     ? context.file_     : aText("<未知源文件>");
	const char* func = context.function_ ? context.function_ : aText("<未知函数>");

	// 仅着色等级标签,来源与消息用默认色
	cfprintf(aLevelColor(level), stderr, "\n[%s] ", aLevelTag(level));
	if (!message.empty())
	{
		// 按长度写出全部字节，消息中含有'\0'时不会被截断
		posix::fputs(StringView(message), stderr);
		// 消息内容超过70个字符时换行
		if(message.size() >= 70)
			posix::fputs("\n", stderr);
		else
			posix::fputs(" ", stderr);
	}
	posix::fprintf(stderr, "(%s:%d)[%s]\n", file, context.line_, func);
}

static std::atomic<MessageHandler> messageHandler{ aDefaultMessageHandler };

} // namespace


void aLogMessageV(ELogLevel level, const MessageLogContext& context, const char* format, va_list ap)
{
    // format 为空时没有消息内容，直接使用空消息，不进入格式化流程
    std::string message;
    if (format)
        posix::vstrformat(message, format, ap);

    // 每次分发只加载一次处理器：
	// 既避免与并发安装产生数据竞争，也避免检查与调用拿到不同的处理器
    MessageHandler handler = messageHandler.load(std::memory_order_acquire);
    // 处理器为空表示已恢复默认处理器（aInstallMessageHandler(nullptr)），而非关闭日志
    if(handler)
        handler(level, context, message);
    else
        aDefaultMessageHandler(level, context, message);
}

void aLogMessage(ELogLevel level, const MessageLogContext& context, const char* format, ...)
{
	va_list ap;
	va_start(ap, format);
	aLogMessageV(level, context, format, ap);
	va_end(ap);
}

MessageHandler aInstallMessageHandler(MessageHandler handler)
{
	return messageHandler.exchange(handler, std::memory_order_acq_rel);
}

AST_NAMESPACE_END
 


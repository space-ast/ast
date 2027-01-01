///
/// @file      SnoptAPI.hpp
/// @brief
/// @details   ~
/// @author    axel
/// @date      27.11.2025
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

#pragma once

#include "AstGlobal.h"
#include "snopt_ast.h"
#include <mutex>

AST_NAMESPACE_BEGIN


class SnoptFunctions
{
public:
	decltype(&snoptproto::snopta_) snopta_{};
	decltype(&snoptproto::sninit_) sninit_{};
	decltype(&snoptproto::snjac_)  snjac_{};
	decltype(&snoptproto::snmema_) snmema_{};
	decltype(&snoptproto::sngeti_) sngeti_{};
	decltype(&snoptproto::sngetr_) sngetr_{};
	decltype(&snoptproto::snseti_) snseti_{};
	decltype(&snoptproto::snsetr_) snsetr_{};
	decltype(&snoptproto::snset_)  snset_{};
	A_DEF_POD_ITERABLE(void*)
};

class AST_OPT_API SnoptAPI: public SnoptFunctions
{
public:
	SnoptAPI() = default;
	~SnoptAPI();
	A_DISABLE_COPY(SnoptAPI)
public:
	static SnoptAPI* Instance();
public:
	/// @brief 加载动态库
	errc_t load();
	
	/// @brief 加载动态库
	/// @param sharedLibPath 动态库路径
	errc_t load(StringView sharedLibPath);

	/// @brief 是否已加载了动态库
	bool isLoaded() const
	{
		std::lock_guard<std::mutex> lock(mutex_);
		return library_ != nullptr;
	}

	/// @brief 卸载动态库
	void unload();
private:
	/// @note 以下函数不加锁，调用方必须已持有 mutex_
	errc_t loadNoLock(StringView sharedLibPath);

	void* library_{};		///< 动态库句柄
	mutable std::mutex mutex_{};	///< 保护动态库加载与函数表发布
};


/// @brief 加载snopt动态库函数
/// @param sharedLibPath
/// @return 成功返回非空，失败返回空
AST_OPT_CAPI SnoptAPI* aSnopt_Load(const char* sharedLibPath);


AST_OPT_CAPI void aSnopt_Unload();


AST_OPT_CAPI SnoptAPI* aSnopt_Find();


AST_OPT_CAPI SnoptAPI* aSnopt_Get();







AST_NAMESPACE_END

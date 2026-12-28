///
/// @file      StartupExtension.hpp
/// @brief     启动扩展
/// @details   插件根对象通过实现本接口，在软件启动完成后执行自定义逻辑
/// @author    axel
/// @date      2026-12-15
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

#pragma once

#include "AstGlobal.h"
#include "AstUtil/PluginInterface.hpp"

AST_NAMESPACE_BEGIN

/*!
    @addtogroup Plugin
    @{
*/

/// @brief 启动扩展
/// @details
/// 插件根对象同时继承 PluginInstance 与本接口，主程序在软件启动完成后调用 onStartup()
/// 一个插件库通过 AST_PLUGIN_METADATA_TEXT(IStartupExtension, "") 声明提供本接口
/// 本接口不需要索引键，主程序可用 aPluginRegistry().plugins<IStartupExtension>() 列出所有这类插件
///
/// @par 插件声明方式
/// @code{.cpp}
/// class MyStartupExtension : public PluginInstance, public IStartupExtension
/// {
/// public:
///     void onStartup() override
///     {
///         // 自定义启动逻辑
///     }
/// };
/// AST_PLUGIN_METADATA_TEXT(IStartupExtension, "")
/// AST_PLUGIN_INSTANCE(MyStartupExtension)
/// @endcode
class AST_UTIL_API IStartupExtension
{
public:
    virtual ~IStartupExtension() = default;

    /// @brief 软件启动后执行自定义逻辑
    /// @note 调用时机、调用线程以及多个插件的调用顺序均由主程序决定
    virtual void onStartup() = 0;
};

/// @brief 启动扩展接口的唯一 ID（插件元数据里的 iid 必须是此值）
#define AST_IID_IStartupExtension "space.ast.AstUtil.IStartupExtension:1"

AST_DECLARE_INTERFACE(IStartupExtension, AST_IID_IStartupExtension)

/// @brief 执行所有的启动扩展
/// @details
/// 尚未扫描插件时会先扫描，然后依次调用每个声明提供 IStartupExtension 的插件的 onStartup()
/// 单个插件加载失败、接口不匹配或抛出异常时记录日志并继续执行其余插件
/// @return 所有插件均成功执行返回 eNoError；任一插件失败返回 eError
/// @note 每次调用都会执行一遍扩展，主程序应在启动完成后只调用一次
AST_UTIL_API errc_t aRunStartupExtensions();

/*! @} */

AST_NAMESPACE_END

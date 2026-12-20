///
/// @file      UiToolkitWindowPrivate.hpp
/// @brief
/// @details
/// @author    axel
/// @date      2026-12-20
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

class QMenuBar;
class QMenu;

AST_NAMESPACE_BEGIN

/*!
    @addtogroup 
    @{
*/


class UiToolkitWindowPrivate
{
public:
    /// @brief 设置菜单栏
    static void setupMenuBar(QMenuBar& menuBar);

    /// @brief 设置文件菜单
    static void setupFileMenu(QMenu& menu);
    
    /// @brief 设置编辑菜单
    static void setupEditMenu(QMenu& menu);

    /// @brief 设置视图菜单
    static void setupViewMenu(QMenu& menu);

    /// @brief 设置插入菜单
    static void setupInsertMenu(QMenu& menu);

    /// @brief 设置分析菜单
    static void setupAnalysisMenu(QMenu& menu);

    /// @brief 设置工具菜单
    static void setupUtilitiesMenu(QMenu& menu);

    /// @brief 设置窗口菜单
    static void setupWindowMenu(QMenu& menu);

    /// @brief 设置帮助菜单
    static void setupHelpMenu(QMenu& menu);
};


/*! @} */

AST_NAMESPACE_END

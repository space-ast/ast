///
/// @file      UiToolkitWindowPrivate.cpp
/// @brief     UiToolkitWindow 菜单初始化实现
/// @details   集中实现主窗口菜单栏及各菜单的初始化逻辑。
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

#include "UiToolkitWindowPrivate.hpp"
#include "AstUiUtil/UiToolPluginManager.hpp"

#include <QAction>
#include <QIcon>
#include <QKeySequence>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QVariant>
#include <QWidget>

AST_NAMESPACE_BEGIN


// ============================================================================
// 顶部菜单栏
// ============================================================================

void UiToolkitWindowPrivate::setupMenuBar(QMenuBar& menuBar)
{
    setupFileMenu(*menuBar.addMenu(UiToolkitWindow::tr("文件(&F)")));
    setupEditMenu(*menuBar.addMenu(UiToolkitWindow::tr("编辑(&E)")));
    setupViewMenu(*menuBar.addMenu(UiToolkitWindow::tr("视图(&V)")));
    setupInsertMenu(*menuBar.addMenu(UiToolkitWindow::tr("插入(&I)")));
    setupAnalysisMenu(*menuBar.addMenu(UiToolkitWindow::tr("分析(&A)")));
    setupUtilitiesMenu(*menuBar.addMenu(UiToolkitWindow::tr("工具(&T)")));
    setupWindowMenu(*menuBar.addMenu(UiToolkitWindow::tr("窗口(&W)")));
    setupHelpMenu(*menuBar.addMenu(UiToolkitWindow::tr("帮助(&H)")));
}

void UiToolkitWindowPrivate::setupFileMenu(QMenu& menu)
{
    auto* newAction = menu.addAction(UiToolkitWindow::tr("新建"));
    newAction->setShortcut(QKeySequence::New);
    menu.addAction(UiToolkitWindow::tr("打开"))->setShortcut(QKeySequence::Open);
    menu.addAction(UiToolkitWindow::tr("保存"))->setShortcut(QKeySequence::Save);
    menu.addSeparator();
    menu.addAction(UiToolkitWindow::tr("退出"))->setShortcut(QKeySequence::Quit);
}

void UiToolkitWindowPrivate::setupEditMenu(QMenu& menu)
{
    Q_UNUSED(menu);
}

void UiToolkitWindowPrivate::setupViewMenu(QMenu& menu)
{
    Q_UNUSED(menu);
}

void UiToolkitWindowPrivate::setupInsertMenu(QMenu& menu)
{
    auto* insertObjectAction = menu.addAction(UiToolkitWindow::tr("对象(&O)..."));
    Q_UNUSED(insertObjectAction);
}

void UiToolkitWindowPrivate::setupAnalysisMenu(QMenu& menu)
{
    Q_UNUSED(menu);
}

void UiToolkitWindowPrivate::setupUtilitiesMenu(QMenu& menu)
{
    Q_UNUSED(menu);
}

void UiToolkitWindowPrivate::setupWindowMenu(QMenu& menu)
{
    Q_UNUSED(menu);
}

void UiToolkitWindowPrivate::setupHelpMenu(QMenu& menu)
{
    Q_UNUSED(menu);
}

AST_NAMESPACE_END

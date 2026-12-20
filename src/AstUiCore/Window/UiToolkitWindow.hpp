///
/// @file      UiToolkitWindow.hpp
/// @brief     航天任务分析主窗口
/// @details   任务分析顶层界面：顶部标准菜单栏
///            + 中央多标签工作区 + 状态栏。
///            作为 AppMissionAnalysis 应用的主窗口视图，独立于 UiMainWindow。
/// @author    axel
/// @date      2026-09-03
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
#include <QList>
#include <QMainWindow>

class QAction;
class QMenu;
class QTabBar;
class QStackedWidget;
class QTabWidget;
class QLabel;

AST_NAMESPACE_BEGIN

class UiToolkitWindowPrivate;

/// @brief 任务分析主窗口
///
/// 界面布局：
/// - 顶部标准菜单栏（文件、编辑、视图、插入、分析、卫星、工具、窗口、帮助）
/// - 中央多标签工作区（当前无默认标签页，由各视图按需添加）
/// - 状态栏（就绪提示、对象信息、坐标、时间步长）
class AST_UICORE_API UiToolkitWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit UiToolkitWindow(QWidget* parent = nullptr);
    ~UiToolkitWindow() override;

    UiToolkitWindow(const UiToolkitWindow&) = delete;
    UiToolkitWindow& operator=(const UiToolkitWindow&) = delete;

    using Private = UiToolkitWindowPrivate;
private:
    void setupUi();

    void setupMenuBar();
    void setupCentral();
    void setupStatusBar();

    // 中央多标签工作区
    QTabWidget* centralTabs_ = nullptr;

    // 底部状态栏
    QLabel* statusReadyLabel_    = nullptr;
    QLabel* statusCoordLabel_    = nullptr;
    QLabel* statusTimeLabel_     = nullptr;
    QLabel* statusTimeStepLabel_ = nullptr;
};

AST_NAMESPACE_END

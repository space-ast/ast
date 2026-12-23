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
class QActionGroup;
class QEvent;
class QMenu;
class QTabBar;
class QStackedWidget;
class QTabWidget;
class QLabel;

AST_NAMESPACE_BEGIN

/// @brief 任务分析主窗口
///
/// 界面布局：
/// - 顶部标准菜单栏（文件、编辑、视图、插入、分析、卫星、工具、窗口、帮助）
/// - 中央多标签工作区（当前无默认标签页，由各视图按需添加）
/// - 状态栏（就绪提示、对象信息、坐标、时间步长）
///
/// 界面语言可在"工具 → 语言"中切换；切换后通过 QEvent::LanguageChange 触发即时重译。
class AST_UICORE_API UiToolkitWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit UiToolkitWindow(QWidget* parent = nullptr);
    ~UiToolkitWindow() override;

    UiToolkitWindow(const UiToolkitWindow&) = delete;
    UiToolkitWindow& operator=(const UiToolkitWindow&) = delete;

protected:
    void changeEvent(QEvent* event) override;

private: // 界面搭建
    /// @brief 搭建全部界面
    void setupUi();

    /// @brief 搭建菜单栏
    void setupMenuBar();

    /// @brief 搭建文件菜单
    void setupMenuFile(QMenu& menu);

    /// @brief 搭建编辑菜单
    void setupMenuEdit(QMenu& menu);

    /// @brief 搭建视图菜单
    void setupMenuView(QMenu& menu);

    /// @brief 搭建插入菜单
    void setupMenuInsert(QMenu& menu);

    /// @brief 搭建分析菜单
    void setupMenuAnalysis(QMenu& menu);

    /// @brief 搭建工具菜单
    void setupMenuUtilities(QMenu& menu);

    /// @brief 搭建窗口菜单
    void setupMenuWindow(QMenu& menu);

    /// @brief 搭建帮助菜单
    void setupMenuHelp(QMenu& menu);

    /// @brief 搭建中央多标签工作区
    void setupCentral();

    /// @brief 搭建状态栏
    void setupStatusBar();

private: // 界面翻译
    /// @brief 重译窗口标题、菜单和状态栏
    void retranslateUi();

    /// @brief 重译菜单栏
    void retranslateMenuBar();

private:
    // 菜单
    QMenu* menuFile_ = nullptr;
    QMenu* menuEdit_ = nullptr;
    QMenu* menuView_ = nullptr;
    QMenu* menuInsert_ = nullptr;
    QMenu* menuAnalysis_ = nullptr;
    QMenu* menuUtilities_ = nullptr;
    QMenu* menuWindow_ = nullptr;
    QMenu* menuHelp_ = nullptr;
    QMenu* menuLanguage_ = nullptr;

    // 动作
    QAction* actionNew_ = nullptr;
    QAction* actionOpen_ = nullptr;
    QAction* actionSave_ = nullptr;
    QAction* actionQuit_ = nullptr;
    QAction* actionInsertObject_ = nullptr;
    QActionGroup* actionGroupLanguage_ = nullptr;
    QAction* actionChinese_ = nullptr;
    QAction* actionEnglish_ = nullptr;

    // 中央多标签工作区
    QTabWidget* centralTabs_ = nullptr;

    // 底部状态栏
    QLabel* statusReadyLabel_     = nullptr;
    QLabel* statusSatelliteLabel_ = nullptr;
    QLabel* statusCoordLabel_     = nullptr;
    QLabel* statusTimeLabel_      = nullptr;
    QLabel* statusTimeStepLabel_  = nullptr;
};

AST_NAMESPACE_END

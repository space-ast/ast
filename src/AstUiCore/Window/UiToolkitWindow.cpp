///
/// @file      UiToolkitWindow.cpp
/// @brief     航天任务分析主窗口实现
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

#include "UiToolkitWindow.hpp"
#include "UiToolkitWindowPrivate.hpp"
#include "AstUiCore/UiScenarioWizard.hpp"
#include "AstUiCore/UiInsertObjectDialog.hpp"
#include "AstCore/TimePoint.hpp"
#include "AstCore/DateTime.hpp"

#include <QAction>
#include <QHBoxLayout>
#include <QIcon>
#include <QKeySequence>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPixmap>
#include <QStatusBar>
#include <QStyle>
#include <QTabWidget>
#include <QVariant>
#include <QWidget>

AST_NAMESPACE_BEGIN

namespace
{

/// @brief 将时间点格式化为窗口使用的时钟时间（如 "7 Sep 2026 04:00:00.000"）
QString formatWallTime(const TimePoint& tp)
{
    DateTime dt{};
    aTimePointToUTC(tp, dt);
    std::string str;
    aDateTimeFormatGregorianEn(dt, str, 3);
    return QString::fromStdString(str);
}

} // namespace

// ============================================================================
// 构造 / 析构
// ============================================================================

UiToolkitWindow::UiToolkitWindow(QWidget* parent)
    : QMainWindow(parent)
{
    setWindowTitle(tr("任务分析"));
    resize(1600, 900);
    setupUi();
}

UiToolkitWindow::~UiToolkitWindow() = default;

// ============================================================================
// 主界面搭建
// ============================================================================

void UiToolkitWindow::setupUi()
{
    setupMenuBar();
    setupCentral();
    setupStatusBar();
}

// ============================================================================
// 顶部菜单栏
// ============================================================================

void UiToolkitWindow::setupMenuBar()
{
    Private::setupMenuBar(*menuBar());
}

// ============================================================================
// 中央多标签工作区
// ============================================================================

void UiToolkitWindow::setupCentral()
{
    centralTabs_ = new QTabWidget(this);
    centralTabs_->setTabsClosable(true);
    centralTabs_->setMovable(true);

    // 关闭标签页时删除对应的视图控件
    connect(centralTabs_, &QTabWidget::tabCloseRequested,
            this, [this](int index) {
        QWidget* w = centralTabs_->widget(index);
        centralTabs_->removeTab(index);
        delete w;
    });

    setCentralWidget(centralTabs_);
}

// ============================================================================
// 底部状态栏
// ============================================================================

void UiToolkitWindow::setupStatusBar()
{
    statusReadyLabel_ = new QLabel(tr("就绪"), this);
    statusBar()->addWidget(statusReadyLabel_);

    auto makeStatusItem = [this](const QIcon& icon, const QString& text) {
        auto* widget = new QWidget(this);
        auto* hbox = new QHBoxLayout(widget);
        hbox->setContentsMargins(4, 0, 4, 0);
        hbox->setSpacing(4);
        if (!icon.isNull())
        {
            auto* iconLabel = new QLabel(widget);
            iconLabel->setPixmap(icon.pixmap(16, 16));
            hbox->addWidget(iconLabel);
        }
        auto* textLabel = new QLabel(text, widget);
        hbox->addWidget(textLabel);
        return widget;
    };

    statusBar()->addPermanentWidget(
        makeStatusItem(style()->standardIcon(QStyle::SP_ComputerIcon), tr("Satellite1")));

    statusCoordLabel_ = new QLabel(tr("(-77.14286, -177.85714)"), this);
    statusBar()->addPermanentWidget(statusCoordLabel_);

    statusTimeLabel_ = new QLabel(tr("7 Sep 2026 04:00:00.000"), this);
    statusBar()->addPermanentWidget(statusTimeLabel_);

    statusTimeStepLabel_ = new QLabel(tr("Time Step: 10.00 sec"), this);
    statusBar()->addPermanentWidget(statusTimeStepLabel_);
}



AST_NAMESPACE_END

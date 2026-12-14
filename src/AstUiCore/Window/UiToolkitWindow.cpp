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
#include "AstUiCore/UiScenarioWizard.hpp"
#include "AstUiCore/UiInsertObjectDialog.hpp"
#include "AstCore/TimePoint.hpp"
#include "AstCore/DateTime.hpp"
#include "AstUiUtil/UiToolPluginManager.hpp"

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
    auto* fileMenu = menuBar()->addMenu(tr("文件(&F)"));
    auto* newAction = fileMenu->addAction(tr("新建"));
    newAction->setShortcut(QKeySequence::New);
    fileMenu->addAction(tr("打开"))->setShortcut(QKeySequence::Open);
    fileMenu->addAction(tr("保存"))->setShortcut(QKeySequence::Save);
    fileMenu->addSeparator();
    fileMenu->addAction(tr("退出"))->setShortcut(QKeySequence::Quit);
    QObject::connect(newAction, &QAction::triggered, this, [this]() {
        createScenario();
    });

    menuBar()->addMenu(tr("编辑(&E)"));
    menuBar()->addMenu(tr("视图(&V)"));
    auto* insertMenu = menuBar()->addMenu(tr("插入(&I)"));
    auto* insertObjectAction = insertMenu->addAction(tr("对象(&O)..."));
    QObject::connect(insertObjectAction, &QAction::triggered, this, [this]() { insertObject(); });
    menuBar()->addMenu(tr("分析(&A)"));
    menuBar()->addMenu(tr("卫星(&S)"));
    auto* toolsMenu = menuBar()->addMenu(tr("工具(&T)"));
    setupPluginToolsMenu(toolsMenu);
    menuBar()->addMenu(tr("窗口(&W)"));
    menuBar()->addMenu(tr("帮助(&H)"));
}

// ============================================================================
// 工具菜单中的界面插件项
// ============================================================================

void UiToolkitWindow::setupPluginToolsMenu(QMenu* menu)
{
    toolsMenu_ = menu;

    // 菜单每次弹出前，按管理器里的最新状态同步动作可用性
    QObject::connect(toolsMenu_, &QMenu::aboutToShow, this, [this]() { syncPluginToolActions(); });

    // 只读插件元数据，不加载动态库
    UiToolPluginManager& toolManager = UiToolPluginManager::Instance();
    toolManager.refresh();
    rebuildPluginToolsMenu();

    // 启用/禁用或清单变化后立即同步菜单里的插件动作
    QObject::connect(&toolManager, &UiToolPluginManager::toolsChanged,
                     this, [this]() { rebuildPluginToolsMenu(); });
    QObject::connect(&toolManager, &UiToolPluginManager::toolEnabledChanged,
                     this, [this](const QString&, bool) { rebuildPluginToolsMenu(); });
}

void UiToolkitWindow::rebuildPluginToolsMenu()
{
    if (!toolsMenu_)
        return;

    // 先整体撤掉上一次生成的插件项（包括分隔线）
    for (QAction* action : pluginToolActions_)
    {
        toolsMenu_->removeAction(action);
        action->deleteLater();
    }
    pluginToolActions_.clear();

    const std::vector<UiToolPluginEntry>& tools = UiToolPluginManager::Instance().tools();
    if (tools.empty())
        return;

    pluginToolActions_.append(toolsMenu_->addSeparator());

    for (const UiToolPluginEntry& info : tools)
    {
        // 禁用的工具不出现在菜单里，只在管理面板中显示以便重新启用
        if (!info.enabled())
            continue;

        const QString id = QString::fromStdString(info.id());

        auto* action = toolsMenu_->addAction(QString::fromStdString(info.title()));
        action->setObjectName(QStringLiteral("PluginTool_%1").arg(id));
        action->setData(QString::fromStdString(info.id()));
        if (!info.tooltip().empty())
            action->setToolTip(QString::fromStdString(info.tooltip()));
        if (!info.iconPath().empty())
            action->setIcon(QIcon(QString::fromStdString(info.iconPath())));

        pluginToolActions_.append(action);

        // 只有真正被点击时才加载插件动态库
        QObject::connect(action, &QAction::triggered, this, [this, id]() {
            UiToolPluginManager& toolManager = UiToolPluginManager::Instance();
            if (toolManager.invoke(id.toStdString(), this))
                return;

            QMessageBox::warning(
                this,
                tr("插件工具"),
                tr("无法运行工具'%1'").arg(id));
        });
    }
}

void UiToolkitWindow::syncPluginToolActions()
{
    UiToolPluginManager& manager = UiToolPluginManager::Instance();
    for (QAction* action : pluginToolActions_)
    {
        if (!action)
            continue;

        // 分隔线没有 data，跳过
        const QVariant toolId = action->data();
        if (!toolId.isValid())
            continue;

        const UiToolPluginEntry* info = manager.tool(toolId.toString().toStdString());
        if (!info || !info->enabled())
        {
            // 禁用的工具不应出现在菜单里，重建一次把它移除
            rebuildPluginToolsMenu();
            return;
        }
        action->setEnabled(true);
    }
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

// ============================================================================
// 新建场景
// ============================================================================

void UiToolkitWindow::createScenario()
{
    UiScenarioWizard dlg(this);
    if (dlg.exec() != QDialog::Accepted)
        return;

    const QString  name  = dlg.scenarioName();
    const TimePoint start = dlg.startTime();
    const QString  startStr = formatWallTime(start);

    // 刷新当前模拟时刻显示（状态栏）
    statusTimeLabel_->setText(startStr);

    statusReadyLabel_->setText(tr("场景已创建: %1").arg(name));
}

// ============================================================================
// 插入对象
// ============================================================================

void UiToolkitWindow::insertObject()
{
    UiInsertObjectDialog dlg(this);
    connect(&dlg, &UiInsertObjectDialog::objectInsertRequested, this,
            [this](const QString& objectType, const QString& method, const QString& centralBody) {
                statusBar()->showMessage(tr("以“%1”方式插入 %2（中心天体 %3）")
                                             .arg(method, objectType, centralBody));
            });
    dlg.exec();
}

AST_NAMESPACE_END

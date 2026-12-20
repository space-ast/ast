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
#include "AstUiUtil/UiTranslator.hpp"

#include <QAction>
#include <QActionGroup>
#include <QEvent>
#include <QHBoxLayout>
#include <QIcon>
#include <QKeySequence>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include <QStatusBar>
#include <QStyle>
#include <QTabWidget>
#include <QWidget>

AST_NAMESPACE_BEGIN

// ============================================================================
// 构造 / 析构
// ============================================================================

UiToolkitWindow::UiToolkitWindow(QWidget* parent)
    : QMainWindow(parent)
{
    resize(1600, 900);
    setupUi();
}

UiToolkitWindow::~UiToolkitWindow() = default;

// ============================================================================
// 语言切换
// ============================================================================

void UiToolkitWindow::changeEvent(QEvent* event)
{
    if (event && event->type() == QEvent::LanguageChange)
        retranslateUi();
    QMainWindow::changeEvent(event);
}

void UiToolkitWindow::retranslateUi()
{
    setWindowTitle(tr("任务分析"));

    retranslateMenuBar();

    statusReadyLabel_->setText(tr("就绪"));
    statusSatelliteLabel_->setText(tr("Satellite1"));
    statusCoordLabel_->setText(tr("(-77.14286, -177.85714)"));
    statusTimeLabel_->setText(tr("7 Sep 2026 04:00:00.000"));
    statusTimeStepLabel_->setText(tr("Time Step: 10.00 sec"));
}

void UiToolkitWindow::retranslateMenuBar()
{
    menuFile_->setTitle(tr("文件(&F)"));
    menuEdit_->setTitle(tr("编辑(&E)"));
    menuView_->setTitle(tr("视图(&V)"));
    menuInsert_->setTitle(tr("插入(&I)"));
    menuAnalysis_->setTitle(tr("分析(&A)"));
    menuUtilities_->setTitle(tr("工具(&T)"));
    menuWindow_->setTitle(tr("窗口(&W)"));
    menuHelp_->setTitle(tr("帮助(&H)"));
    menuLanguage_->setTitle(tr("语言(&L)"));

    actionNew_->setText(tr("新建"));
    actionOpen_->setText(tr("打开"));
    actionSave_->setText(tr("保存"));
    actionQuit_->setText(tr("退出"));
    actionInsertObject_->setText(tr("对象(&O)..."));

    // 语言切换也可能由代码或快捷键触发，这里同步刷新勾选状态
    const std::string language = UiTranslator::Instance().currentLanguage();
    actionChinese_->setChecked(language == "zh");
    actionEnglish_->setChecked(language == "en");
}

// ============================================================================
// 主界面搭建
// ============================================================================

void UiToolkitWindow::setupUi()
{
    setupMenuBar();
    setupCentral();
    setupStatusBar();
    retranslateUi();
}

// ============================================================================
// 顶部菜单栏
// ============================================================================

void UiToolkitWindow::setupMenuBar()
{
    menuFile_ = new QMenu(this);
    menuFile_->setObjectName(QStringLiteral("menuFile"));
    menuBar()->addMenu(menuFile_);
    setupMenuFile(*menuFile_);

    menuEdit_ = new QMenu(this);
    menuEdit_->setObjectName(QStringLiteral("menuEdit"));
    menuBar()->addMenu(menuEdit_);
    setupMenuEdit(*menuEdit_);

    menuView_ = new QMenu(this);
    menuView_->setObjectName(QStringLiteral("menuView"));
    menuBar()->addMenu(menuView_);
    setupMenuView(*menuView_);

    menuInsert_ = new QMenu(this);
    menuInsert_->setObjectName(QStringLiteral("menuInsert"));
    menuBar()->addMenu(menuInsert_);
    setupMenuInsert(*menuInsert_);

    menuAnalysis_ = new QMenu(this);
    menuAnalysis_->setObjectName(QStringLiteral("menuAnalysis"));
    menuBar()->addMenu(menuAnalysis_);
    setupMenuAnalysis(*menuAnalysis_);

    menuUtilities_ = new QMenu(this);
    menuUtilities_->setObjectName(QStringLiteral("menuUtilities"));
    menuBar()->addMenu(menuUtilities_);
    setupMenuUtilities(*menuUtilities_);

    menuWindow_ = new QMenu(this);
    menuWindow_->setObjectName(QStringLiteral("menuWindow"));
    menuBar()->addMenu(menuWindow_);
    setupMenuWindow(*menuWindow_);

    menuHelp_ = new QMenu(this);
    menuHelp_->setObjectName(QStringLiteral("menuHelp"));
    menuBar()->addMenu(menuHelp_);
    setupMenuHelp(*menuHelp_);
}

void UiToolkitWindow::setupMenuFile(QMenu& menu)
{
    actionNew_ = new QAction(&menu);
    actionNew_->setObjectName(QStringLiteral("actionNew"));
    menu.addAction(actionNew_);
    actionNew_->setShortcut(QKeySequence::New);

    actionOpen_ = new QAction(&menu);
    actionOpen_->setObjectName(QStringLiteral("actionOpen"));
    menu.addAction(actionOpen_);
    actionOpen_->setShortcut(QKeySequence::Open);

    actionSave_ = new QAction(&menu);
    actionSave_->setObjectName(QStringLiteral("actionSave"));
    menu.addAction(actionSave_);
    actionSave_->setShortcut(QKeySequence::Save);

    menu.addSeparator();

    actionQuit_ = new QAction(&menu);
    actionQuit_->setObjectName(QStringLiteral("actionQuit"));
    menu.addAction(actionQuit_);
    actionQuit_->setShortcut(QKeySequence::Quit);
}

void UiToolkitWindow::setupMenuEdit(QMenu& menu)
{
    Q_UNUSED(menu);
}

void UiToolkitWindow::setupMenuView(QMenu& menu)
{
    Q_UNUSED(menu);
}

void UiToolkitWindow::setupMenuInsert(QMenu& menu)
{
    actionInsertObject_ = new QAction(&menu);
    actionInsertObject_->setObjectName(QStringLiteral("actionInsertObject"));
    menu.addAction(actionInsertObject_);
}

void UiToolkitWindow::setupMenuAnalysis(QMenu& menu)
{
    Q_UNUSED(menu);
}

void UiToolkitWindow::setupMenuUtilities(QMenu& menu)
{
    menuLanguage_ = new QMenu(this);
    menuLanguage_->setObjectName(QStringLiteral("menuLanguage"));
    menu.addMenu(menuLanguage_);

    actionGroupLanguage_ = new QActionGroup(menuLanguage_);
    actionGroupLanguage_->setObjectName(QStringLiteral("actionGroupLanguage"));
    actionGroupLanguage_->setExclusive(true);

    auto addLanguageAction = [this](const QString& text, const QString& code,
                                    const char* objectName) -> QAction*
    {
        QAction* action = new QAction(text, menuLanguage_);
        menuLanguage_->addAction(action);
        action->setObjectName(QString::fromLatin1(objectName));
        action->setData(code);
        action->setCheckable(true);
        actionGroupLanguage_->addAction(action);
        QObject::connect(action, &QAction::triggered, this, [this, code]()
        {
            UiTranslator::Instance().setLanguage(code.toStdString());
        });
        return action;
    };

    actionChinese_ = addLanguageAction(QStringLiteral("简体中文"), QStringLiteral("zh"),
                                       "actionChinese");
    actionEnglish_ = addLanguageAction(QStringLiteral("English"), QStringLiteral("en"),
                                       "actionEnglish");
}

void UiToolkitWindow::setupMenuWindow(QMenu& menu)
{
    Q_UNUSED(menu);
}

void UiToolkitWindow::setupMenuHelp(QMenu& menu)
{
    Q_UNUSED(menu);
}

// ============================================================================
// 中央多标签工作区
// ============================================================================

void UiToolkitWindow::setupCentral()
{
    centralTabs_ = new QTabWidget(this);
    centralTabs_->setObjectName(QStringLiteral("centralTabs"));
    centralTabs_->setTabsClosable(true);
    centralTabs_->setMovable(true);

    // 关闭标签页时删除对应的视图控件
    connect(centralTabs_, &QTabWidget::tabCloseRequested, this,
            [this](int index)
    {
        QWidget* widget = centralTabs_->widget(index);
        centralTabs_->removeTab(index);
        delete widget;
    });

    setCentralWidget(centralTabs_);
}

// ============================================================================
// 底部状态栏
// ============================================================================

void UiToolkitWindow::setupStatusBar()
{
    statusReadyLabel_ = new QLabel(this);
    statusReadyLabel_->setObjectName(QStringLiteral("statusReadyLabel"));
    statusBar()->addWidget(statusReadyLabel_);

    auto makeStatusItem = [this](const QIcon& icon, QLabel* textLabel)
    {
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
        hbox->addWidget(textLabel);
        return widget;
    };

    statusSatelliteLabel_ = new QLabel(this);
    statusSatelliteLabel_->setObjectName(QStringLiteral("statusSatelliteLabel"));
    statusBar()->addPermanentWidget(
        makeStatusItem(style()->standardIcon(QStyle::SP_ComputerIcon),
                       statusSatelliteLabel_));

    statusCoordLabel_ = new QLabel(this);
    statusCoordLabel_->setObjectName(QStringLiteral("statusCoordLabel"));
    statusBar()->addPermanentWidget(statusCoordLabel_);

    statusTimeLabel_ = new QLabel(this);
    statusTimeLabel_->setObjectName(QStringLiteral("statusTimeLabel"));
    statusBar()->addPermanentWidget(statusTimeLabel_);

    statusTimeStepLabel_ = new QLabel(this);
    statusTimeStepLabel_->setObjectName(QStringLiteral("statusTimeStepLabel"));
    statusBar()->addPermanentWidget(statusTimeStepLabel_);
}

AST_NAMESPACE_END

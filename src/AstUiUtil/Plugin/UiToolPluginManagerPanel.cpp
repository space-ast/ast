///
/// @file      UiToolPluginManagerPanel.cpp
/// @brief     工具插件管理面板实现
/// @author    axel
/// @date      2026-12-14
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

#include "UiToolPluginManagerPanel.hpp"

#include <QAbstractItemView>
#include <QBrush>
#include <QColor>
#include <QDesktopServices>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QIcon>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPalette>
#include <QPushButton>
#include <QSignalBlocker>
#include <QStyledItemDelegate>
#include <QStyleOptionViewItem>
#include <QTreeWidget>
#include <QTreeWidgetItem>
#include <QUrl>
#include <QVBoxLayout>

AST_NAMESPACE_BEGIN

namespace
{

/// @brief 列表列号
enum EColumn
{
    kColumnTitle = 0,   ///< 工具标题（带启用复选框）
    kColumnId,          ///< 工具 id
    kColumnPlugin,      ///< 所属插件文件名
    kColumnState,       ///< 运行期状态
};

/// @brief 条目上保存工具 id 的角色
constexpr int kToolIdRole = Qt::UserRole;

/// @brief 条目上保存"必需工具"标记的角色
constexpr int kRequiredRole = Qt::UserRole + 1;

/// @brief std::string → QString
QString toQString(const std::string& text)
{
    return QString::fromStdString(text);
}

/// @brief 必需工具的复选框按禁用态绘制（置灰），但整行仍可选中
class RequiredToolDelegate : public QStyledItemDelegate
{
public:
    explicit RequiredToolDelegate(QObject* parent = nullptr)
        : QStyledItemDelegate(parent)
    {
    }

protected:
    void initStyleOption(QStyleOptionViewItem* option,
                         const QModelIndex& index) const override
    {
        QStyledItemDelegate::initStyleOption(option, index);

        if (index.column() != kColumnTitle || !index.data(kRequiredRole).toBool())
            return;

        // 去掉 Enabled，复选框按禁用配色绘制；文字颜色保持正常
        option->state &= ~QStyle::State_Enabled;
        option->palette.setColor(QPalette::Disabled, QPalette::Text,
                                 option->palette.color(QPalette::Active, QPalette::Text));
        option->palette.setColor(QPalette::Disabled, QPalette::HighlightedText,
                                 option->palette.color(QPalette::Active, QPalette::HighlightedText));
    }
};

} // namespace


UiToolPluginManagerPanel::UiToolPluginManagerPanel(QWidget* parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("ToolPluginManagerPanel"));
    setupUi();

    // 首次显示时给出当前扫描结果；调用方也可以稍后再次 refresh()
    refresh();
}


UiToolPluginManagerPanel::~UiToolPluginManagerPanel() = default;


int UiToolPluginManagerPanel::toolCount() const
{
    return toolsView_ ? toolsView_->topLevelItemCount() : 0;
}


std::string UiToolPluginManagerPanel::selectedToolId() const
{
    const QTreeWidgetItem* item = toolsView_ ? toolsView_->currentItem() : nullptr;
    if (!item)
        return std::string();
    return item->data(kColumnTitle, kToolIdRole).toString().toStdString();
}


void UiToolPluginManagerPanel::refresh()
{
    UiToolPluginManager::Instance().refresh();
    rebuildList();
}


bool UiToolPluginManagerPanel::setToolEnabled(StringView id, bool enabled)
{
    UiToolPluginManager& manager = UiToolPluginManager::Instance();
    if (manager.setToolEnabled(id, enabled) != eNoError)
        return false;

    // 启用状态变化后立即写入默认配置，下次启动由 load() 恢复
    const errc_t saveRc = manager.save();

    const QString toolId = toQString(std::string(id));
    const UiToolPluginEntry* info = manager.tool(id);
    if (info)
    {
        if (QTreeWidgetItem* item = findItem(toolId))
        {
            const QSignalBlocker blocker(toolsView_);
            updateItem(item, *info);
        }
    }

    updateSummary();
    updateActions();
    updateDetails();

    // 保存失败不影响内存中的运行期状态，只在详情栏提示
    if (saveRc != eNoError && detailLabel_)
        detailLabel_->setText(tr("启用状态已更新，但保存默认配置失败。"));

    emit toolEnabledChanged(toolId, enabled);
    return true;
}


// ============================================================================
// 界面搭建
// ============================================================================

void UiToolPluginManagerPanel::setupUi()
{
    setWindowTitle(tr("工具插件管理"));
    resize(1800, 1000);
    setMinimumSize(520, 320);

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(10, 10, 10, 10);
    root->setSpacing(8);

    // 顶部：统计信息 + 筛选框
    auto* header = new QHBoxLayout();
    header->setSpacing(8);

    summaryLabel_ = new QLabel(this);
    summaryLabel_->setObjectName(QStringLiteral("ToolPluginSummary"));
    header->addWidget(summaryLabel_, 1);

    filterEdit_ = new QLineEdit(this);
    filterEdit_->setObjectName(QStringLiteral("ToolPluginFilter"));
    filterEdit_->setPlaceholderText(tr("筛选：名称 / ID / 插件路径"));
    filterEdit_->setClearButtonEnabled(true);
    filterEdit_->setFixedWidth(240);
    header->addWidget(filterEdit_);

    root->addLayout(header);

    // 工具清单
    toolsView_ = new QTreeWidget(this);
    toolsView_->setObjectName(QStringLiteral("ToolPluginList"));
    toolsView_->setColumnCount(4);
    toolsView_->setHeaderLabels({ tr("工具"), tr("ID"), tr("插件"), tr("状态") });
    toolsView_->setRootIsDecorated(false);
    // 避免 QSS 没有定义 QTreeWidget 的 alternate-background-color 的情况下
    // 交替行默认使用系统调色板的浅色背景，在深色皮肤下与文字颜色冲突
    // 这里保持单色背景，让程序 QSS 的 QTreeWidget 规则统一控制
    toolsView_->setAlternatingRowColors(false);
    toolsView_->setUniformRowHeights(true);
    toolsView_->setIconSize(QSize(16, 16));
    toolsView_->setSelectionMode(QAbstractItemView::SingleSelection);
    toolsView_->setSelectionBehavior(QAbstractItemView::SelectRows);
    toolsView_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    toolsView_->setAllColumnsShowFocus(true);
    toolsView_->setItemDelegate(new RequiredToolDelegate(toolsView_));

    QHeaderView* headerView = toolsView_->header();
    headerView->setSectionResizeMode(kColumnTitle, QHeaderView::Interactive);
    headerView->setSectionResizeMode(kColumnId, QHeaderView::Interactive);
    headerView->setSectionResizeMode(kColumnPlugin, QHeaderView::Interactive);
    headerView->setSectionResizeMode(kColumnState, QHeaderView::Interactive);

    root->addWidget(toolsView_, 1);

    // 选中工具的插件路径与错误详情
    detailLabel_ = new QLabel(this);
    detailLabel_->setObjectName(QStringLiteral("ToolPluginDetails"));
    detailLabel_->setWordWrap(true);
    detailLabel_->setTextInteractionFlags(Qt::TextSelectableByMouse);
    detailLabel_->setMinimumHeight(32);
    root->addWidget(detailLabel_);

    // 底部操作按钮
    auto* buttons = new QHBoxLayout();
    buttons->setSpacing(8);

    refreshButton_ = new QPushButton(tr("刷新"), this);
    refreshButton_->setObjectName(QStringLiteral("ToolPluginRefreshButton"));

    runButton_ = new QPushButton(tr("运行"), this);
    runButton_->setObjectName(QStringLiteral("ToolPluginRunButton"));

    openFolderButton_ = new QPushButton(tr("打开插件目录"), this);
    openFolderButton_->setObjectName(QStringLiteral("ToolPluginOpenFolderButton"));

    buttons->addWidget(refreshButton_);
    buttons->addWidget(runButton_);
    buttons->addWidget(openFolderButton_);
    buttons->addStretch(1);
    root->addLayout(buttons);

    connect(refreshButton_, &QPushButton::clicked,
            this, &UiToolPluginManagerPanel::onRefreshClicked);
    connect(runButton_, &QPushButton::clicked,
            this, &UiToolPluginManagerPanel::onRunClicked);
    connect(openFolderButton_, &QPushButton::clicked,
            this, &UiToolPluginManagerPanel::onOpenPluginFolderClicked);
    connect(filterEdit_, &QLineEdit::textChanged,
            this, &UiToolPluginManagerPanel::onFilterChanged);
    connect(toolsView_, &QTreeWidget::itemSelectionChanged,
            this, &UiToolPluginManagerPanel::onSelectionChanged);
    connect(toolsView_, &QTreeWidget::itemChanged,
            this, &UiToolPluginManagerPanel::onItemChanged);
}


// ============================================================================
// 列表维护
// ============================================================================

void UiToolPluginManagerPanel::rebuildList()
{
    if (!toolsView_)
        return;

    const std::string selected = selectedToolId();
    const QString filter = filterEdit_ ? filterEdit_->text() : QString();

    {
        // 重建期间屏蔽勾选/选择信号，避免把程序性更新当成用户操作
        const QSignalBlocker blocker(toolsView_);
        toolsView_->clear();

        UiToolPluginManager& manager = UiToolPluginManager::Instance();
        for (const UiToolPluginEntry& info : manager.tools())
        {
            auto* item = new QTreeWidgetItem(toolsView_);
            item->setData(kColumnTitle, kToolIdRole, toQString(info.id()));
            updateItem(item, info);
        }

        if (!selected.empty())
        {
            if (QTreeWidgetItem* item = findItem(toQString(selected)))
                toolsView_->setCurrentItem(item);
        }
    }

    // 首次有工具时按内容自适应列宽；之后列宽由用户拖动调整，刷新时保持不变
    if (!columnsAutoFit_ && toolsView_->topLevelItemCount() > 0)
    {
        for (int column = 0; column < toolsView_->columnCount(); ++column)
            toolsView_->resizeColumnToContents(column);
        columnsAutoFit_ = true;
    }

    applyFilter(filter);
    updateSummary();
    updateActions();
    updateDetails();

    emit toolsRefreshed();
}


void UiToolPluginManagerPanel::updateItem(QTreeWidgetItem* item, const UiToolPluginEntry& info)
{
    if (!item)
        return;

    if (info.required())
        item->setFlags(item->flags() & ~Qt::ItemIsUserCheckable);
    else
        item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
    item->setCheckState(kColumnTitle, info.enabled() ? Qt::Checked : Qt::Unchecked);
    item->setData(kColumnTitle, kRequiredRole, info.required());

    item->setText(kColumnTitle, toQString(info.title()));
    if (!info.iconPath().empty())
        item->setIcon(kColumnTitle, QIcon(toQString(info.iconPath())));
    else
        item->setIcon(kColumnTitle, QIcon());

    item->setText(kColumnId, toQString(info.id()));

    const QString pluginPath = toQString(info.pluginPath());
    item->setText(kColumnPlugin, pluginPath.isEmpty() ? tr("（未关联插件）")
                                                      : QFileInfo(pluginPath).fileName());
    item->setToolTip(kColumnPlugin, pluginPath);

    const bool failed = info.state() == EUiToolState::eLoadFailed
                        || info.state() == EUiToolState::eIncompatible
                        || info.state() == EUiToolState::eInvokeFailed;

    item->setText(kColumnState, info.enabled() ? stateText(info.state()) : tr("已禁用"));
    item->setForeground(kColumnState, failed ? QBrush(QColor(0xC0, 0x00, 0x00)) : QBrush());

    QString tip = toQString(info.tooltip());
    if (tip.isEmpty())
        tip = toQString(info.title());
    if (!info.error().empty())
        tip += QStringLiteral("\n") + toQString(info.error());
    if (info.required())
        tip += QStringLiteral("\n") + tr("必需工具，不能禁用");
    item->setToolTip(kColumnTitle, tip);
}


void UiToolPluginManagerPanel::updateSummary()
{
    if (!summaryLabel_)
        return;

    const std::vector<UiToolPluginEntry>& tools = UiToolPluginManager::Instance().tools();
    int enabled = 0;
    int abnormal = 0;
    for (const UiToolPluginEntry& info : tools)
    {
        if (info.enabled())
            ++enabled;
        if (info.state() != EUiToolState::eNormal)
            ++abnormal;
    }

    QString text = tr("共 %1 个工具，已启用 %2 个").arg(static_cast<int>(tools.size())).arg(enabled);
    if (abnormal > 0)
        text += tr("，其中 %1 个异常").arg(abnormal);
    summaryLabel_->setText(text);
}


void UiToolPluginManagerPanel::updateActions()
{
    const UiToolPluginEntry* info = currentEntry();

    if (runButton_)
        runButton_->setEnabled(info != nullptr && info->enabled());

    if (openFolderButton_)
        openFolderButton_->setEnabled(info != nullptr && !info->pluginPath().empty());
}


void UiToolPluginManagerPanel::updateDetails()
{
    if (!detailLabel_)
        return;

    const UiToolPluginEntry* info = currentEntry();
    if (!info)
    {
        detailLabel_->setText(tr("选中一个工具可查看所属插件与最近一次失败原因。"));
        return;
    }

    QString text = tr("插件：%1").arg(toQString(info->pluginPath()));
    if (!info->error().empty())
        text += tr("    最近错误：%1").arg(toQString(info->error()));
    else if (info->state() != EUiToolState::eNormal)
        text += tr("    状态：%1").arg(stateText(info->state()));
    detailLabel_->setText(text);
}


void UiToolPluginManagerPanel::applyFilter(const QString& text)
{
    if (!toolsView_)
        return;

    const QString needle = text.trimmed();
    for (int i = 0; i < toolsView_->topLevelItemCount(); ++i)
    {
        QTreeWidgetItem* item = toolsView_->topLevelItem(i);
        if (!item)
            continue;

        bool match = needle.isEmpty();
        if (!match)
        {
            for (int column = 0; column < toolsView_->columnCount() && !match; ++column)
                match = item->text(column).contains(needle, Qt::CaseInsensitive);
            if (!match)
                match = item->toolTip(kColumnPlugin).contains(needle, Qt::CaseInsensitive);
        }

        item->setHidden(!match);
    }

    // 当前行被筛掉后不应继续作为"运行/定位"的目标
    if (QTreeWidgetItem* current = toolsView_->currentItem())
    {
        if (current->isHidden())
        {
            const QSignalBlocker blocker(toolsView_);
            toolsView_->setCurrentItem(nullptr);
        }
    }

    updateActions();
    updateDetails();
}


// ============================================================================
// 查找
// ============================================================================

QTreeWidgetItem* UiToolPluginManagerPanel::findItem(const QString& id) const
{
    if (!toolsView_)
        return nullptr;

    for (int i = 0; i < toolsView_->topLevelItemCount(); ++i)
    {
        QTreeWidgetItem* item = toolsView_->topLevelItem(i);
        if (item && item->data(kColumnTitle, kToolIdRole).toString() == id)
            return item;
    }
    return nullptr;
}


const UiToolPluginEntry* UiToolPluginManagerPanel::currentEntry() const
{
    const std::string id = selectedToolId();
    if (id.empty())
        return nullptr;
    return UiToolPluginManager::Instance().tool(id);
}


QString UiToolPluginManagerPanel::stateText(EUiToolState state) const
{
    switch (state)
    {
    case EUiToolState::eNormal:
        return tr("正常");
    case EUiToolState::eLoadFailed:
        return tr("加载失败");
    case EUiToolState::eIncompatible:
        return tr("接口不兼容");
    case EUiToolState::eInvokeFailed:
        return tr("调用失败");
    }
    return tr("未知");
}


// ============================================================================
// 交互
// ============================================================================

void UiToolPluginManagerPanel::onRefreshClicked()
{
    refresh();
}


void UiToolPluginManagerPanel::onRunClicked()
{
    const std::string id = selectedToolId();
    if (id.empty())
        return;

    const bool ok = UiToolPluginManager::Instance().invoke(id, window());

    // invoke() 期间插件可能触发管理器刷新，重建列表以同步状态与错误信息
    rebuildList();

    if (QTreeWidgetItem* item = findItem(toQString(id)))
    {
        const QSignalBlocker blocker(toolsView_);
        toolsView_->setCurrentItem(item);
    }
    updateActions();
    updateDetails();

    if (!ok)
    {
        const UiToolPluginEntry* info = UiToolPluginManager::Instance().tool(id);
        const QString reason = (info && !info->error().empty())
                                   ? toQString(info->error())
                                   : tr("工具未能运行（可能已被禁用或接口不兼容）。");
        detailLabel_->setText(reason);
        QMessageBox::warning(this, tr("插件工具"), reason);
    }

    emit toolInvoked(toQString(id), ok);
}


void UiToolPluginManagerPanel::onOpenPluginFolderClicked()
{
    const UiToolPluginEntry* info = currentEntry();
    if (!info)
        return;

    const QString path = toQString(info->pluginPath());
    if (path.isEmpty())
        return;

    const QFileInfo fileInfo(path);
    QDesktopServices::openUrl(QUrl::fromLocalFile(fileInfo.absolutePath()));
}


void UiToolPluginManagerPanel::onFilterChanged(const QString& text)
{
    applyFilter(text);
}


void UiToolPluginManagerPanel::onSelectionChanged()
{
    updateActions();
    updateDetails();
}


void UiToolPluginManagerPanel::onItemChanged(QTreeWidgetItem* item, int column)
{
    if (!item || column != kColumnTitle)
        return;

    const QString id = item->data(kColumnTitle, kToolIdRole).toString();
    if (id.isEmpty())
        return;

    const bool enabled = item->checkState(kColumnTitle) == Qt::Checked;
    if (!setToolEnabled(id.toStdString(), enabled))
    {
        // 管理器拒绝时把复选框恢复成实际状态
        if (const UiToolPluginEntry* info = UiToolPluginManager::Instance().tool(id.toStdString()))
        {
            const QSignalBlocker blocker(toolsView_);
            updateItem(item, *info);
        }
    }
}

AST_NAMESPACE_END

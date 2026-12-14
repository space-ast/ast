///
/// @file      UiToolPluginManagerPanel.hpp
/// @brief     工具插件管理面板
/// @details   以列表方式展示扫描到的工具插件，支持启用/禁用、刷新清单、
///            运行工具以及定位插件文件所在目录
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

#pragma once

#include "AstGlobal.h"
#include "AstUiUtil/UiToolPluginManager.hpp"
#include <QString>
#include <QWidget>
#include <string>

class QLabel;
class QLineEdit;
class QPushButton;
class QTreeWidget;
class QTreeWidgetItem;

AST_NAMESPACE_BEGIN

/*!
    @addtogroup ToolPlugin
    @{
*/

/// @brief 工具插件管理面板
/// @details
/// 面板不持有插件清单，所有数据都来自 UiToolPluginManager
/// 刷新、启用/禁用等操作直接作用于管理器，因此与"工具"菜单共享同一份运行期状态：
/// - 复选框取消勾选后，对应工具在菜单里也会变灰，invoke() 会被拒绝
/// - 刷新会重新扫描插件元数据，已加载的动态库不会卸载
class AST_UIUTIL_API UiToolPluginManagerPanel : public QWidget
{
    Q_OBJECT

public:
    explicit UiToolPluginManagerPanel(QWidget* parent = nullptr);
    ~UiToolPluginManagerPanel() override;

    A_DISABLE_COPY(UiToolPluginManagerPanel)

    /// @brief 重新扫描插件并重建工具列表
    /// @details 必须在主线程调用；会保留各工具的启用状态
    void refresh();

    /// @brief 当前列表中的工具数量（不受筛选影响）
    int toolCount() const;

    /// @brief 当前选中的工具 id
    /// @return 工具 id；没有选中时返回空串
    std::string selectedToolId() const;

    /// @brief 启用或禁用指定工具
    /// @param id 工具 id
    /// @param enabled 是否启用
    /// @return 成功返回 true；工具不存在返回 false
    /// @note 只影响运行期状态，不写入配置文件
    bool setToolEnabled(StringView id, bool enabled);

Q_SIGNALS:
    /// @brief 工具清单被刷新（插件扫描结果可能已变化）
    void toolsRefreshed();

    /// @brief 某个工具的启用状态发生变化
    void toolEnabledChanged(const QString& id, bool enabled);

    /// @brief 面板发起的一次工具调用结束
    void toolInvoked(const QString& id, bool ok);

private Q_SLOTS:
    void onRefreshClicked();
    void onRunClicked();
    void onOpenPluginFolderClicked();
    void onFilterChanged(const QString& text);
    void onSelectionChanged();
    void onItemChanged(QTreeWidgetItem* item, int column);

private:
    void setupUi();
    void rebuildList();
    void updateItem(QTreeWidgetItem* item, const UiToolPluginEntry& info);
    void updateSummary();
    void updateActions();
    void updateDetails();
    void applyFilter(const QString& text);

    /// @brief 按 id 查找列表行
    QTreeWidgetItem* findItem(const QString& id) const;

    /// @brief 当前选中行对应的工具条目
    const UiToolPluginEntry* currentEntry() const;

    /// @brief 状态枚举的界面文本
    QString stateText(EUiToolState state) const;

    QTreeWidget*  toolsView_     = nullptr;  ///< 工具清单列表
    QLineEdit*    filterEdit_    = nullptr;  ///< 筛选输入框
    QLabel*       summaryLabel_  = nullptr;  ///< 清单统计
    QLabel*       detailLabel_   = nullptr;  ///< 选中工具的插件路径与最近错误
    QPushButton*  refreshButton_ = nullptr;  ///< 刷新清单
    QPushButton*  runButton_     = nullptr;  ///< 运行选中工具
    QPushButton*  openFolderButton_ = nullptr;  ///< 打开插件所在目录

    bool columnsAutoFit_{false};  ///< 是否已完成首次按内容自适应列宽
};

/*! @} */

AST_NAMESPACE_END

///
/// @file      guiToolPluginManagerPanel.cpp
/// @brief     工具插件管理面板测试
/// @details   验证面板与 UiToolPluginManager 的清单同步、启用/禁用和筛选行为；
///            管理面板插件可用时，还会加载插件并验证非模态窗口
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

#include "ast/Test.hpp"

#ifdef AST_WITH_QT

#include "ast/UiToolPluginManager.hpp"
#include "ast/UiToolPluginManagerPanel.hpp"

#include <QApplication>
#include <QDialog>
#include <QLineEdit>
#include <QTreeWidget>
#include <QTreeWidgetItem>

#include <string>

AST_USING_NAMESPACE

TEST(UiToolPluginManagerPanel, ReflectsManagerTools)
{
    UiToolPluginManagerPanel panel;
    panel.refresh();

    EXPECT_EQ(panel.toolCount(),
              static_cast<int>(UiToolPluginManager::Instance().tools().size()));

    QTreeWidget* view = panel.findChild<QTreeWidget*>(QStringLiteral("ToolPluginList"));
    ASSERT_TRUE(view != nullptr);
    EXPECT_EQ(view->topLevelItemCount(), panel.toolCount());
}

TEST(UiToolPluginManagerPanel, ToggleToolEnabled)
{
    UiToolPluginManager& manager = UiToolPluginManager::Instance();
    manager.refresh();

    // 必需工具不能被禁用，必须选择可选工具来测试禁用
    std::string id;
    for (const UiToolPluginEntry& tool : manager.tools())
    {
        if (!tool.required())
        {
            id = tool.id();
            break;
        }
    }

    // 未构建示例插件时没有可选工具可测，跳过
    if (id.empty())
        return;

    const bool original = manager.tool(id)->enabled();

    UiToolPluginManagerPanel panel;

    EXPECT_TRUE(panel.setToolEnabled(id, false));

    const UiToolPluginEntry* info = manager.tool(id);
    ASSERT_TRUE(info != nullptr);
    EXPECT_FALSE(info->enabled());

    QTreeWidget* view = panel.findChild<QTreeWidget*>(QStringLiteral("ToolPluginList"));
    ASSERT_TRUE(view != nullptr);
    const QList<QTreeWidgetItem*> rows = view->findItems(QString::fromStdString(id), Qt::MatchExactly, 1);
    ASSERT_TRUE(rows.size() == 1);
    EXPECT_TRUE(rows.first()->checkState(0) == Qt::Unchecked);

    // 不存在的工具不能改状态，面板也不应误报成功
    EXPECT_FALSE(panel.setToolEnabled("__missing__", true));

    // 恢复原状态，避免影响其它用例
    EXPECT_TRUE(panel.setToolEnabled(id, original));
    ASSERT_TRUE(manager.tool(id) != nullptr);
    EXPECT_EQ(manager.tool(id)->enabled(), original);
}

TEST(UiToolPluginManagerPanel, RefreshKeepsEnabledState)
{
    UiToolPluginManager& manager = UiToolPluginManager::Instance();
    manager.refresh();

    std::string id;
    for (const UiToolPluginEntry& tool : manager.tools())
    {
        if (!tool.required())
        {
            id = tool.id();
            break;
        }
    }
    if (id.empty())
        return;  // 未构建示例插件时跳过

    const bool original = manager.tool(id)->enabled();

    UiToolPluginManagerPanel panel;
    ASSERT_TRUE(panel.setToolEnabled(id, false));

    // 重新扫描元数据不应把用户禁用的工具恢复成启用
    panel.refresh();
    const UiToolPluginEntry* info = manager.tool(id);
    ASSERT_TRUE(info != nullptr);
    EXPECT_FALSE(info->enabled());

    QTreeWidget* view = panel.findChild<QTreeWidget*>(QStringLiteral("ToolPluginList"));
    ASSERT_TRUE(view != nullptr);
    const QList<QTreeWidgetItem*> rows = view->findItems(QString::fromStdString(id), Qt::MatchExactly, 1);
    ASSERT_TRUE(rows.size() == 1);
    EXPECT_TRUE(rows.first()->checkState(0) == Qt::Unchecked);

    EXPECT_TRUE(panel.setToolEnabled(id, original));
}

TEST(UiToolPluginManagerPanel, FilterHidesRows)
{
    UiToolPluginManagerPanel panel;

    QTreeWidget* view = panel.findChild<QTreeWidget*>(QStringLiteral("ToolPluginList"));
    QLineEdit* filter = panel.findChild<QLineEdit*>(QStringLiteral("ToolPluginFilter"));
    ASSERT_TRUE(view != nullptr);
    ASSERT_TRUE(filter != nullptr);

    if (view->topLevelItemCount() == 0)
        return;  // 未构建示例插件时跳过

    filter->setText(QStringLiteral("__no_such_tool__"));
    for (int i = 0; i < view->topLevelItemCount(); ++i)
        EXPECT_TRUE(view->topLevelItem(i)->isHidden());

    // 清空筛选后所有行恢复可见
    filter->clear();
    for (int i = 0; i < view->topLevelItemCount(); ++i)
        EXPECT_FALSE(view->topLevelItem(i)->isHidden());
}


TEST(UiToolPluginManagerPanel, EventLoop)
{
    UiToolPluginManager& manager = UiToolPluginManager::Instance();
    manager.refresh();

    UiToolPluginManagerPanel panel;
    panel.show();

    const int rc = qApp->exec();
    EXPECT_EQ(rc, 0);
}

int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}

#else
#include <stdio.h>
int main()
{
    puts("没有启用Qt库");
    return 0;
}
#endif

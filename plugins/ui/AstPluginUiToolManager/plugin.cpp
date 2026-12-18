///
/// @file      plugin.cpp
/// @brief     工具插件管理面板插件：把管理 UI 作为普通工具插件提供
/// @details   主程序不内置管理面板；点击“工具”菜单里的“插件管理”时才加载本库，
///            面板以非模态对话框打开，便于在面板里继续运行其它工具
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

#include "AstGlobal.h"
#include "AstUtil/PluginInterface.hpp"
#include "AstUiUtil/UiToolProvider.hpp"
#include "AstUiUtil/UiToolPluginManagerPanel.hpp"

#include <QDialog>
#include <QPointer>
#include <QVBoxLayout>

AST_USING_NAMESPACE

namespace
{

/// @brief 工具插件管理面板的提供者
/// @details
/// 必须用非模态对话框：invoke() 返回后管理器才会解除调用重入保护，
/// 面板里的“运行”按钮才能继续调用其它工具
class PluginManagerToolProvider : public PluginInstance, public IUiToolProvider
{
public:
    void invoke(StringView key, QWidget* parent) override
    {
        if (key != "plugin-manager")
            return;

        // 同一时间只保留一个管理面板，重复点击时把已有窗口提到前台
        if (dialog_)
        {
            dialog_->show();
            dialog_->raise();
            dialog_->activateWindow();
            return;
        }

        auto* dialog = new QDialog(parent);
        dialog->setObjectName(QStringLiteral("ToolPluginManagerDialog"));
        dialog->setWindowTitle(QObject::tr("工具插件管理"));
        dialog->setAttribute(Qt::WA_DeleteOnClose);
        dialog->resize(820, 520);

        auto* layout = new QVBoxLayout(dialog);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->addWidget(new UiToolPluginManagerPanel(dialog));

        dialog_ = dialog;
        dialog->show();
    }

private:
    QPointer<QDialog> dialog_;  ///< 已打开的管理面板窗口
};

} // namespace

/// @brief 插件元数据：工具清单在扫描阶段即可读出，无需加载动态库
AST_PLUGIN_METADATA_JSON(IUiToolProvider, R"json(
{
  "api": 1,
  "tools": {
    "plugin-manager": {
      "title": { 
        "zh": "插件管理", 
        "en": "Plugin Manager", 
        "es": "Administrador de complementos" 
      },
      "tooltip": { 
        "zh": "查看、启用或禁用已安装的工具插件", 
        "en": "View, enable or disable installed tool plugins", 
        "es": "Ver, habilitar o deshabilitar los complementos de herramientas instalados" 
      },
      "order": -999,
      "required": true
    }
  }
}
)json")

/// @brief 插件实例入口
AST_PLUGIN_INSTANCE(PluginManagerToolProvider)

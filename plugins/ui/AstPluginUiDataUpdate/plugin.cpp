///
/// @file      plugin.cpp
/// @brief
/// @details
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
#include "AstUiDataUpdate/UiDataUpdate.hpp"

AST_USING_NAMESPACE

namespace
{

/// @brief 动态数据更新工具提供者
class DataUpdateToolProvider : public PluginInstance, public IUiToolProvider
{
public:
    void invoke(StringView key, QWidget* parent) override
    {
        if (key != "data_update")
            return;

        UiDataUpdate dialog(parent);
        dialog.exec();
    }
};

} // namespace

/// @brief 插件元数据：工具清单在扫描阶段即可读出，无需加载动态库
AST_PLUGIN_METADATA_JSON(IUiToolProvider, R"json(
{
  "api": 1,
  "tools": {
    "data_update": {
      "title": { 
        "zh": "动态数据更新", 
        "en": "Data Update", 
        "es": "Actualización de datos" 
      },
      "tooltip": { 
        "zh": "查看数据文件状态并更新动态数据", 
        "en": "View data file status and update dynamic data", 
        "es": "Ver el estado de los archivos de datos y actualizar los datos dinámicos" 
      },
      "order": 20
    }
  }
}
)json")

/// @brief 插件实例入口
AST_PLUGIN_INSTANCE(DataUpdateToolProvider)

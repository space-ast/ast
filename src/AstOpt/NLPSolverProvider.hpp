///
/// @file      NLPSolverProvider.hpp
/// @brief     非线性规划求解器插件接口
/// @details   定义 NLP 求解器提供者接口，以及按插件键创建求解器和查询可用求解器的宿主接口
/// @author    axel
/// @date      2026-12-29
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
#include "AstUtil/PluginInterface.hpp"
#include "AstUtil/StringView.hpp"
#include "NLPSolver.hpp"
#include <string>
#include <vector>

AST_NAMESPACE_BEGIN

/*!
    @addtogroup Opt
    @{
*/

/// @brief 非线性规划求解器提供者接口
/// @details 由求解器插件实现，插件根对象同时继承 PluginInstance 与本接口，
///          主程序通过插件注册表按索引键查找提供者并创建求解器实例。
///
/// @par 插件声明方式
/// @code{.cpp}
/// class MySolverProvider : public PluginInstance, public INLPSolverProvider
/// {
/// public:
///     INLPSolver* create(StringView key) const override
///     {
///         if (key == "mysolver")
///             return new MySolver();
///         return nullptr;
///     }
/// };
/// AST_PLUGIN_METADATA(INLPSolverProvider, "mysolver")
/// AST_PLUGIN_INSTANCE(MySolverProvider)
/// @endcode
class AST_OPT_API INLPSolverProvider
{
public:
    virtual ~INLPSolverProvider() = default;

    /// @brief 创建非线性规划求解器实例
    /// @return 求解器实例；所有权归调用方，创建失败时返回 nullptr
    virtual INLPSolver* create(StringView key) const = 0;
};

/// @brief 非线性规划求解器提供者接口的唯一 ID（插件元数据里的 iid 必须是此值）
#define AST_IID_INLPSolverProvider "space.ast.AstOpt.INLPSolverProvider"

AST_DECLARE_INTERFACE(INLPSolverProvider, AST_IID_INLPSolverProvider)

/// @brief 按插件索引键创建非线性规划求解器
/// @param name 求解器索引键，如 "ipopt"
/// @return 求解器实例；未找到插件或创建失败时返回 nullptr。所有权归调用方
/// @note 尚未扫描插件时会先自动扫描
AST_OPT_API INLPSolver* aNLPNewSolver(StringView name);

/// @brief 列出已发现插件提供的非线性规划求解器索引键
AST_OPT_API std::vector<std::string> aNLPSolverNames();

/*! @} */

AST_NAMESPACE_END

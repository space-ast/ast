///
/// @file      GMATCompat.hpp
/// @brief
/// @details
/// @author    axel
/// @date      2026-12-06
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

#include "AstGMATGlobal.hpp"

AST_NAMESPACE_BEGIN

/*!
    @addtogroup 
    @{
*/

/// 创建 GMAT 对象
/// @param objectType 对象类型，如 "Spacecraft"
/// @param objectName 对象名称
/// @param parentScope 父作用域
/// @return 创建的 GMAT 对象指针，或 nullptr 表示失败
AST_GMAT_CAPI Object* aCreateGMATObject(StringView objectType, StringView objectName, Object* parentScope = nullptr);


AST_GMAT_CAPI errc_t aRunGMATScriptFile(StringView filepath);


AST_GMAT_CAPI errc_t aRunGMATScript(StringView script);


AST_GMAT_CAPI errc_t aLoadGMATScriptFile(StringView filepath, Scenario& scenario);


AST_GMAT_CAPI errc_t aLoadGMATScript(StringView script, Scenario& scenario);

/*! @} */

AST_NAMESPACE_END

///
/// @file      ModJulianDate.hpp
/// @brief     
/// @details   ~
/// @author    axel
/// @date      30.11.2025
/// @copyright 版权所有 (C) 2025-present, ast项目.
///
/// ast项目（https://github.com/space-ast/ast）
/// 本项目基于 Apache 2.0 开源许可证分发。
/// 您可在遵守许可证条款的前提下使用、修改和分发本软件。
/// 许可证全文请见：
/// 
///    http://www.apache.org/licenses/LICENSE-2.0
/// 
/// 重要须知：
/// 软件按“现有状态”提供，无任何明示或暗示的担保条件。
/// 除非法律要求或书面同意，作者与贡献者不承担任何责任。
/// 使用本软件所产生的风险，需由您自行承担。
 
#pragma once
 
#include "AstGlobal.h"
#include "JulianDate.hpp"

AST_NAMESPACE_BEGIN


/*!
    @addtogroup Time
    @{
*/

/// @brief 简约儒略日
class ModJulianDate: protected JulianDate
{
public:
    AST_DISABLE_ASSIGN_TO_TEMPORARY(ModJulianDate)

    using JulianDate::JulianDate;

    using JulianDate::day;
    using JulianDate::second;
    using JulianDate::setDay;
    using JulianDate::setSecond;
    using JulianDate::getDaySecond;
    using JulianDate::setDaySecond;
    using JulianDate::dayFractional;
    using JulianDate::setDayFractional;

    using JulianDate::impreciseDay;
    using JulianDate::setImpreciseDay;

    using JulianDate::operator +=;
    using JulianDate::operator -=;
    using JulianDate::operator +;
    using JulianDate::operator -;


};


/*! @} */
 
AST_NAMESPACE_END
 

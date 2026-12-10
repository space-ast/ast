///
/// @file      MEEDynamics.hpp
/// @brief     改进春分点轨道根数动力学
/// @details
/// @author    axel
/// @date      2026-12-10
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

AST_NAMESPACE_BEGIN

/*!
    @addtogroup 
    @{
*/


/// @brief 计算改进春分点轨道根数（MEE）状态导数
/// @param mee         MEE 状态 [半通径, f, g, h, k, L]
/// @param acc_rtn     摄动加速度，RTN（径向-横向-法向）分量 [a_r, a_t, a_n]
/// @param gm          天体引力常数
/// @param mee_dot     输出：MEE 状态导数 [半通径速率, f_dot, g_dot, h_dot, k_dot, L_dot]
AST_CORE_CAPI void mee_dynamics(const double mee[6], double acc_rtn[3], double gm, double mee_dot[6]);


/// @brief 改进春分点轨道根数（MEE）状态与协态的时间导数
/// @details 状态方程采用 MEE 的 Gauss 变分形式，摄动加速度为 RTN 系下的分量
///          协态方程为 dλ/dt = -(df/dx)^T·λ
/// @param mee         MEE 状态 [半通径, f, g, h, k, L]
/// @param costate     MEE 协态 λ，与 mee 同维
/// @param acc_rtn     摄动加速度，RTN（径向-横向-法向）分量 [a_r, a_t, a_n]
/// @param gm          天体引力常数
/// @param mee_dot     输出：MEE 状态导数 [半通径速率, f_dot, g_dot, h_dot, k_dot, L_dot]
/// @param costate_dot 输出：协态导数
AST_CORE_CAPI void mee_costate_dynamics(
    const double mee[6],
    const double costate[6],
    const double acc_rtn[3],
    double gm,
    double mee_dot[6],
    double costate_dot[6]
);


/*! @} */

AST_NAMESPACE_END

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
AST_CORE_CAPI void mee_dynamics(
    const double mee[6], 
    double acc_rtn[3], 
    double gm, 
    double mee_dot[6]
);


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


/// @brief 计算春分点轨道根数（MEE）对应的控制影响矩阵 B
/// @details 状态方程与推力加速度的关系：
///              dx/dt = f(x) + B(x)·u
///          其中 u 为 RTN 系推力加速度
///          B 的第 j 列为状态对 u_j 的偏导，即 B = ∂(dx/dt)/∂u
/// @param mee     MEE 状态 [半通径, f, g, h, k, L]
/// @param gm      天体引力常数
/// @param mat_b   输出：6×3 控制影响矩阵，mat_b[i][j] = ∂ẋ_i/∂u_j
AST_CORE_CAPI void mee_thrust_matrix(const double mee[6], double gm, double mat_b[6][3]);


/// @brief 计算 MEE 协态对应的开关函数（RTN 系）
/// @details 开关函数定义为 s = Bᵀ·λ，其中 B 为控制影响矩阵、λ 为 MEE 协态
///          由其计算时间最优以及能量最优问题的控制律
/// @param mee         MEE 状态 [半通径, f, g, h, k, L]
/// @param costate     MEE 协态 λ，与 mee 同维
/// @param gm          天体引力常数
/// @param switch_rtn  输出：RTN 系开关函数矢量 [s_r, s_t, s_n]
/// @return 开关函数的模 ‖s‖，可用于判断是否处于奇异弧（‖s‖ ≈ 0）
AST_CORE_CAPI double mee_switch_function(
    const double mee[6],
    const double costate[6],
    double gm,
    double switch_rtn[3]
);


/// @brief 计算时间最优（最短时间）指标下的最优推力加速度
/// @details 性能指标 J = ∫1 dt，Hamilton 函数为
///              H = λᵀ·(f(x) + B(x)·u) + 1
///          在推力加速度幅值约束 ‖u‖ ≤ acc_max 下最小化 H，得控制律
///              u* = -acc_max · s/‖s‖,  s = Bᵀ·λ
///          即推力始终以最大幅值施加，方向与开关函数相反，切换时推力瞬时反向
/// @param mee      MEE 状态 [半通径, f, g, h, k, L]
/// @param costate  MEE 协态 λ，与 mee 同维
/// @param gm       天体引力常数
/// @param acc_max  最大推力加速度幅值（非负，单位与 mee、gm 一致，如 km/s²）
/// @param acc_rtn  输出：RTN 系最优推力加速度 [a_r, a_t, a_n]
/// @note 当 ‖s‖ = 0 时推力方向不定（奇异弧），此时输出零加速度
AST_CORE_CAPI void mee_time_optimal_acceleration(
    const double mee[6],
    const double costate[6],
    double gm,
    double acc_max,
    double acc_rtn[3]
);


/*! @} */

AST_NAMESPACE_END

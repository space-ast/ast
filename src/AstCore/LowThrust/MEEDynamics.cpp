///
/// @file      MEEDynamics.cpp
/// @brief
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

#include "MEEDynamics.hpp"
#include <cmath>

AST_NAMESPACE_BEGIN


namespace {

/// @brief MEE Gauss 变分方程中与推力加速度相关的系数，以及二体引起的 L 变化率
struct MEEThrustTerms
{
	double D6{};		///< 二体引起的 L 变化率
	double B[6][3]{};	///< 推力加速度系数矩阵
};

/// @brief 由 MEE 状态计算 Gauss 变分方程中与推力加速度相关的系数
static MEEThrustTerms mee_thrust_terms(const double mee[6], double gm)
{
	const double p = mee[0], f = mee[1], g = mee[2], h = mee[3], k = mee[4], L = mee[5]; //, m = x[6];

	const double cl = cos(L);
	const double sl = sin(L);
	const double w = 1.0 + f * cl + g * sl;
	const double s2 = 1.0 + h * h + k * k;
	const double aa = sqrt(p / gm);
	const double aaw = aa / w;
	const double s3c4 = h * sl - k * cl;

	MEEThrustTerms terms{};
	terms.D6 = sqrt(gm * p) * w * w / p / p;
	terms.B[0][1] = aaw * 2.0 * p;
	terms.B[1][0] = aa * sl;
	terms.B[1][1] = aaw * ((1.0 + w) * cl + f);
	terms.B[2][0] = -aa * cl;
	terms.B[2][1] = aaw * ((1.0 + w) * sl + g);
	terms.B[3][2] = aaw * s2 * cl / 2.0;
	terms.B[4][2] = aaw * s2 * sl / 2.0;
	terms.B[5][2] = aaw * s3c4;
	terms.B[2][2] = terms.B[5][2] * f;
	terms.B[1][2] = -terms.B[5][2] * g;
	return terms;
}

} // namespace


void mee_dynamics(const double mee[6], double acc_rtn[3], double gm, double mee_dot[6])
{
	const MEEThrustTerms terms = mee_thrust_terms(mee, gm);

	mee_dot[0] = terms.B[0][1] * acc_rtn[1];
	mee_dot[1] = terms.B[1][0] * acc_rtn[0] + terms.B[1][1] * acc_rtn[1] + terms.B[1][2] * acc_rtn[2];
	mee_dot[2] = terms.B[2][0] * acc_rtn[0] + terms.B[2][1] * acc_rtn[1] + terms.B[2][2] * acc_rtn[2];
	mee_dot[3] = terms.B[3][2] * acc_rtn[2];
	mee_dot[4] = terms.B[4][2] * acc_rtn[2];
	mee_dot[5] = terms.B[5][2] * acc_rtn[2] + terms.D6;
}


void mee_thrust_matrix(const double mee[6], double gm, double mat_b[6][3])
{
	const MEEThrustTerms terms = mee_thrust_terms(mee, gm);

	mat_b[0][0] = terms.B[0][0];	mat_b[0][1] = terms.B[0][1];	mat_b[0][2] = terms.B[0][2];
	mat_b[1][0] = terms.B[1][0];	mat_b[1][1] = terms.B[1][1];	mat_b[1][2] = terms.B[1][2];
	mat_b[2][0] = terms.B[2][0];	mat_b[2][1] = terms.B[2][1];	mat_b[2][2] = terms.B[2][2];
	mat_b[3][0] = terms.B[3][0];	mat_b[3][1] = terms.B[3][1];	mat_b[3][2] = terms.B[3][2];
	mat_b[4][0] = terms.B[4][0];	mat_b[4][1] = terms.B[4][1];	mat_b[4][2] = terms.B[4][2];
	mat_b[5][0] = terms.B[5][0];	mat_b[5][1] = terms.B[5][1];	mat_b[5][2] = terms.B[5][2];
}


double mee_switch_function(const double mee[6], const double costate[6], double gm, double switch_rtn[3])
{
	double mat_b[6][3];
	mee_thrust_matrix(mee, gm, mat_b);

	// s = Bᵀ·λ
	switch_rtn[0] = mat_b[1][0] * costate[1] + mat_b[2][0] * costate[2];
	switch_rtn[1] = mat_b[0][1] * costate[0] + mat_b[1][1] * costate[1] + mat_b[2][1] * costate[2];
	switch_rtn[2] = mat_b[1][2] * costate[1] + mat_b[2][2] * costate[2] + mat_b[3][2] * costate[3] + mat_b[4][2] * costate[4] + mat_b[5][2] * costate[5];

	return sqrt(switch_rtn[0] * switch_rtn[0] + switch_rtn[1] * switch_rtn[1] + switch_rtn[2] * switch_rtn[2]);
}


void mee_time_optimal_acceleration(const double mee[6], const double costate[6], double gm, double acc_max, double acc_rtn[3])
{
	double switch_rtn[3];
	const double switch_norm = mee_switch_function(mee, costate, gm, switch_rtn);

	if (switch_norm > 0.0)
	{
		// u* = -acc_max·s/‖s‖，即推力以最大幅值沿开关函数反方向施加
		const double k = -acc_max / switch_norm;
		acc_rtn[0] = k * switch_rtn[0];
		acc_rtn[1] = k * switch_rtn[1];
		acc_rtn[2] = k * switch_rtn[2];
	}
	else
	{
		// 奇异弧：开关函数为零，推力方向不定
		acc_rtn[0] = 0.0;
		acc_rtn[1] = 0.0;
		acc_rtn[2] = 0.0;
	}
}


void mee_costate_dynamics(const double mee[6], const double costate[6], const double acc_rtn[3], double gm, double mee_dot[6], double costate_dot[6])
{
	const double p = mee[0], f = mee[1], g = mee[2], h = mee[3], k = mee[4], L = mee[5]; //, m = x[6];

	double cl = cos(L);
	double sl = sin(L);
	double w = 1.0 + f * cl + g * sl;
	double s2 = 1.0 + h * h + k * k;
	double aa = sqrt(p / gm);
	double aaw = aa / w;
	double s3c4 = h * sl - k * cl;

	double D6 = sqrt(gm * p) * w * w / p / p;

	double M12 = aaw * 2.0 * p;
	double M21 = aa * sl;
	double M22 = aaw * ((1.0 + w) * cl + f);
	double M31 = -aa * cl;
	double M32 = aaw * ((1.0 + w) * sl + g);
	double M43 = aaw * s2 * cl / 2.0;
	double M53 = aaw * s2 * sl / 2.0;
	double M63 = aaw * s3c4;
	double M33 = M63 * f;
	double M23 = -M63 * g;

	// 状态微分方程
	mee_dot[0] = M12 * acc_rtn[1];
	mee_dot[1] = M21 * acc_rtn[0] + M22 * acc_rtn[1] + M23 * acc_rtn[2];
	mee_dot[2] = M31 * acc_rtn[0] + M32 * acc_rtn[1] + M33 * acc_rtn[2];
	mee_dot[3] = M43 * acc_rtn[2];
	mee_dot[4] = M53 * acc_rtn[2];
	mee_dot[5] = M63 * acc_rtn[2] + D6;

	double s1c2 = -f * sl + g * cl;
	double slw = sl / w;
	double clw = cl / w;
	double s1c2w = s1c2 / w;
	double c3s4 = h * cos(L) + k * sin(L);

	double D11 = -1.5 * D6 / p;
	double D12 = D6 * 2.0 * clw;
	double D13 = D6 * 2.0 * slw;
	double D16 = D6 * 2.0 * s1c2w;
	// ∂M/∂p
	double M1112 = 1.5 * M12 / p;
	double M1121 = 0.5 * M21 / p;
	double M1122 = 0.5 * M22 / p;
	double M1123 = 0.5 * M23 / p;
	double M1131 = 0.5 * M31 / p;
	double M1132 = 0.5 * M32 / p;
	double M1133 = 0.5 * M33 / p;
	double M1143 = 0.5 * M43 / p;
	double M1153 = 0.5 * M53 / p;
	double M1163 = 0.5 * M63 / p;

	double M1212 = -M12 * clw;
	double M1312 = -M12 * slw;
	double M1612 = -M12 * s1c2w;

	double M1621 = aa * cl;
	double M1631 = aa * sl;

	double M1222 = -M22 * clw + aaw * (cl * cl + 1.0);
	double M1322 = -M22 * slw + aaw * sl * cl;
	double M1622 = -M22 * s1c2w + aaw * (s1c2 * cl - (1.0 + w) * sl);

	double M1232 = -M32 * clw + aaw * sl * cl;
	double M1332 = -M32 * slw + aaw * (sl * sl + 1.0);
	double M1632 = -M32 * s1c2w + aaw * ((1.0 + w) * cl + s1c2 * sl);

	double M1263 = -M63 * clw;
	double M1363 = -M63 * slw;
	double M1463 = aaw * sl;
	double M1563 = -aaw * cl;
	double M1663 = -M63 * s1c2w + aaw * c3s4;

	double M1223 = -M23 * clw;
	double M1323 = -M23 * slw - M63;
	double M1423 = -aaw * sl * g;
	double M1523 = aaw * cl * g;
	double M1623 = -M23 * s1c2w - aaw * c3s4 * g;

	double M1233 = -M33 * clw + M63;
	double M1333 = -M33 * slw;
	double M1433 = aaw * sl * f;
	double M1533 = -aaw * cl * f;
	double M1633 = -M33 * s1c2w + aaw * c3s4 * f;

	double M1243 = -M43 * clw;
	double M1343 = -M43 * slw;
	double M1443 = aaw * cl * h;
	double M1543 = aaw * cl * k;
	double M1643 = -M43 * s1c2w - M43 * tan(L);

	double M1253 = -M53 * clw;
	double M1353 = -M53 * slw;
	double M1453 = aaw * sl * h;
	double M1553 = aaw * sl * k;
	double M1653 = -M53 * s1c2w + M43;

	costate_dot[0] = -(acc_rtn[0] * (costate[2] * M1131 + costate[1] * M1121)
				   + acc_rtn[1] * (costate[0] * M1112 + costate[1] * M1122 + costate[2] * M1132)
				   + acc_rtn[2] * (costate[1] * M1123 + costate[2] * M1133 + costate[3] * M1143 + costate[4] * M1153 + costate[5] * M1163)
				   + costate[5] * D11);
	costate_dot[1] = -(acc_rtn[1] * (costate[0] * M1212 + costate[1] * M1222 + costate[2] * M1232)
				   + acc_rtn[2] * (costate[1] * M1223 + costate[2] * M1233 + costate[3] * M1243 + costate[4] * M1253 + costate[5] * M1263)
				   + costate[5] * D12);
	costate_dot[2] = -(acc_rtn[1] * (costate[0] * M1312 + costate[1] * M1322 + costate[2] * M1332)
				   + acc_rtn[2] * (costate[1] * M1323 + costate[2] * M1333 + costate[3] * M1343 + costate[4] * M1353 + costate[5] * M1363)
				   + costate[5] * D13);
	costate_dot[3] = -acc_rtn[2] * (costate[1] * M1423 + costate[2] * M1433 + costate[3] * M1443 + costate[4] * M1453 + costate[5] * M1463);
	costate_dot[4] = -acc_rtn[2] * (costate[1] * M1523 + costate[2] * M1533 + costate[3] * M1543 + costate[4] * M1553 + costate[5] * M1563);
	costate_dot[5] = -(acc_rtn[0] * (costate[1] * M1621 + costate[2] * M1631) 
				   + acc_rtn[1] * (costate[0] * M1612 + costate[1] * M1622 + costate[2] * M1632)
				   + acc_rtn[2] * (costate[1] * M1623 + costate[2] * M1633 + costate[3] * M1643 + costate[4] * M1653 + costate[5] * M1663)
				   + costate[5] * D16);
}

AST_NAMESPACE_END

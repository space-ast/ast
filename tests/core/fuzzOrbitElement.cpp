///
/// @file      fuzzOrbitElement.cpp
/// @brief
/// @details
/// @author    axel
/// @date      2026-12-12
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
#include "ast/OrbitElement.hpp"
#include "ast/FuzzTest.hpp"

AST_USING_NAMESPACE

void fuzzOrbitElement(double a, double e, double i, double raan, double argperi, double trueA)
{
    array6d oe{a, e, i, raan, argperi, trueA};
    Vector3d pos, vel;
    coe2rv(oe.data(), kEarthGrav, pos.data(), vel.data());
    array6d oe2;
    rv2coe(pos.data(), vel.data(), kEarthGrav, oe2.data());
    Vector3d pos2, vel2;
    coe2rv(oe2.data(), kEarthGrav, pos2.data(), vel2.data());
    EXPECT_NEAR(pos[0], pos2[0], 1e-5);
    EXPECT_NEAR(pos[1], pos2[1], 1e-5);
    EXPECT_NEAR(pos[2], pos2[2], 1e-5);
    EXPECT_NEAR(vel[0], vel2[0], 1e-8);
    EXPECT_NEAR(vel[1], vel2[1], 1e-8);
    EXPECT_NEAR(vel[2], vel2[2], 1e-8);
}


FUZZ_TEST(OrbitElementTest, fuzzOrbitElement)
    .WithDomains(fuzztest::InRange(6.6e6, 4.2e7),
                 fuzztest::InRange(0.0, 0.99),
                 fuzztest::InRange(0.0, kPI - 0.05),
                 fuzztest::InRange(0.0, 2.0 * kPI),
                 fuzztest::InRange(0.0, 2.0 * kPI),
                 fuzztest::InRange(0.0, 2.0 * kPI));

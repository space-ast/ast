///
/// @file      testMeanElement.cpp
/// @brief
/// @details
/// @author    axel
/// @date      2026-12-25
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

#include "ast/MeanElement.hpp"
#include "ast/Test.hpp"
#include "ast/Literals.hpp"
#include "ast/RunTime.hpp"
#include "ast/CelestialBody.hpp"

AST_USING_NAMESPACE
using namespace literals;


TEST(MeanElementTest, BrouwerMeanLongToOsculating)
{
    auto earth = aGetEarth();
    double j2 = earth->getJ2();
    double j3 = earth->getJ3();
    double j4 = earth->getJ4();
    double j5 = earth->getJ5();
    double re = earth->getGravityRefDistance();

    MeanElements bml{6678137., 0., 28.5_deg, 0., 0., 0.};
    KeplerianElementsM osc;
    aBrouwerMeanLongToOsculating(bml, j2, j3, j4, j5, re, osc);
    printf("osc: %s\n", osc.toString().c_str());

    KeplerianElementsM oscExpected{
        6680389.3083767611533403_m, 
        0.0013454510289566,
        28.5177954647326679_deg,
        0.0,
        20.9545721021865354_deg,
        339.0454278978133402_deg
    };
    for(int i = 0; i < 6; ++i)
    {
        EXPECT_NEAR(osc[i], oscExpected[i], 1e-12 * std::abs(oscExpected[i])) << "i = " << i;
    }
}

TEST(MeanElementTest, BrouwerMeanShortToOsculating)
{
    auto earth = aGetEarth();
    double j2 = earth->getJ2();
    double j3 = earth->getJ3();
    double j4 = earth->getJ4();
    double j5 = earth->getJ5();
    double re = earth->getGravityRefDistance();

    MeanElements bml{6678137., 0., 28.5_deg, 0., 0., 0.};
    KeplerianElementsM osc;
    aBrouwerMeanShortToOsculating(bml, j2, re, osc);
    printf("osc: %s\n", osc.toString().c_str());

    KeplerianElementsM oscExpected{
        6680389.3083767639473081_m,
        0.0012564686442259,
        28.5177954647327141_deg,
        0.0,
        0,
        0
    };
    for(int i = 0; i < 6; ++i)
    {
        EXPECT_NEAR(osc[i], oscExpected[i], 1e-14 * std::abs(oscExpected[i])) << "i = " << i;
    }
}

GTEST_MAIN()
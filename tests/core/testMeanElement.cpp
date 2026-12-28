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


namespace {

void expectEquinoctialNear(
    const KeplerianElementsM& actual,
    const KeplerianElementsM& expected,
    double tolerance,
    const char* caseName
)
{
    EquinoctialElements actualEq;
    EquinoctialElements expectedEq;
    aKeplerianToEquinoctial(actual, actualEq);
    aKeplerianToEquinoctial(expected, expectedEq);

    EXPECT_NEAR(actualEq.a_, expectedEq.a_, tolerance * std::abs(expectedEq.a_)) << caseName;
    EXPECT_NEAR(actualEq.h_, expectedEq.h_, tolerance * (1.0 + std::abs(expectedEq.h_))) << caseName;
    EXPECT_NEAR(actualEq.k_, expectedEq.k_, tolerance * (1.0 + std::abs(expectedEq.k_))) << caseName;
    EXPECT_NEAR(actualEq.p_, expectedEq.p_, tolerance * (1.0 + std::abs(expectedEq.p_))) << caseName;
    EXPECT_NEAR(actualEq.q_, expectedEq.q_, tolerance * (1.0 + std::abs(expectedEq.q_))) << caseName;
    EXPECT_NEAR(
        aNormalizeAngleNegPiToPi(actualEq.lambda_ - expectedEq.lambda_),
        0.0,
        tolerance
    ) << caseName << ", lambda";
}

} // namespace


TEST(MeanElementTest, BrouwerMeanLongToOsculating)
{
    // case 1
    {
        auto earth = aGetEarth();

        MeanElements bml{6678137., 0., 28.5_deg, 0., 0., 0.};
        KeplerianElementsM osc;
        aBrouwerMeanLongToOsculating(bml, *earth, osc);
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
            double tolerance = 1e-12 * (std::abs(oscExpected[i]) + 1.0);
            EXPECT_NEAR(osc[i], oscExpected[i], tolerance) << "i = " << i;
        }
    }
    // case 2
    {
        auto earth = aGetEarth();
        MeanElements mean{7000000., 0.01, 45.0_deg, 0.5, 1.0, 2.0};
        KeplerianElementsM osc;
        aBrouwerMeanLongToOsculating(mean, *earth, osc);
        printf("osc: %s\n", osc.toString().c_str());

        KeplerianElementsM oscExpected{
            7004497.7059686062857509_m, 
            0.0104142862924934,
            45.0182133232185109_deg,
            0.4998649904615398_rad,
            1.1195078348885281_rad,
            1.8804821304497323_rad
        };
        EXPECT_NEAR(osc[0], oscExpected[0], 1e-14 * std::abs(oscExpected[0]));
        EXPECT_NEAR(osc[1], oscExpected[1], 1e-14 * std::abs(oscExpected[1]));
        EXPECT_NEAR(osc[2], oscExpected[2], 1e-14 * std::abs(oscExpected[2]));
        EXPECT_NEAR(osc[3], oscExpected[3], 1e-14 * std::abs(oscExpected[3]));
        EXPECT_NEAR(osc[4], oscExpected[4], 1e-8  * std::abs(oscExpected[4]));
        EXPECT_NEAR(osc[5], oscExpected[5], 1e-13 * std::abs(oscExpected[5]));
    }
}

TEST(MeanElementTest, BrouwerMeanLongCriticalInclinationKeepsLongitude)
{
    auto earth = aGetEarth();
    const double inclinations[] = {63.4_deg, 116.6_deg};

    int index = 0;
    for (double inclination : inclinations)
    {
        SCOPED_TRACE(index++);
        const MeanElements mean{7000000.0, 0.01, inclination, 0.5, 1.0, 2.0};
        const double expectedLongitude = mean.raan() + mean.argper() + mean.meanA();

        KeplerianElementsM osc;
        ASSERT_EQ(eNoError, aBrouwerMeanLongToOsculating(mean, *earth, osc));

        // 临界倾角下长周期修正被抑制，但仍应保留输入的平经度
        const double longitude = osc.raan() + osc.argper() + osc.meanA();
        EXPECT_NEAR(
            aNormalizeAngleNegPiToPi(longitude - expectedLongitude),
            0.0,
            1e-3
        );
    }
}

TEST(MeanElementTest, BrouwerMeanLongZeroZonalCoefficients)
{
    const MeanElements mean{7000000.0, 0.01, 45.0_deg, 0.5, 1.0, 2.0};
    KeplerianElementsM osc;

    // 带谐系数全为零时不产生摄动，输出应与输入一致
    ASSERT_EQ(
        eNoError,
        aBrouwerMeanLongToOsculating(mean, 0.0, 0.0, 0.0, 0.0, 6378137.0, osc)
    );
    for (int i = 0; i < 6; ++i)
    {
        EXPECT_DOUBLE_EQ(osc[i], mean[i]) << "i = " << i;
    }

    // J2 为零但存在高阶带谐系数时当前实现不支持
    EXPECT_EQ(
        eErrorInvalidParam,
        aBrouwerMeanLongToOsculating(mean, 0.0, 1e-6, 0.0, 0.0, 6378137.0, osc)
    );
    std::printf("osc: %s\n", osc.toString().c_str());

    EXPECT_EQ(
        eErrorInvalidParam,
        aBrouwerMeanLongToOsculating(mean, 0.0, 0.0, 1e-6, 0.0, 6378137.0, osc)
    );
    std::printf("osc: %s\n", osc.toString().c_str());

    EXPECT_EQ(
        eErrorInvalidParam,
        aBrouwerMeanLongToOsculating(mean, 0.0, 0.0, 0.0, 1e-6, 6378137.0, osc)
    );
    std::printf("osc: %s\n", osc.toString().c_str());
    
}

TEST(MeanElementTest, BrouwerMeanShortToOsculating)
{
    // case 1
    {
        auto earth = aGetEarth();

        MeanElements bml{6678137., 0., 28.5_deg, 0., 0., 0.};
        KeplerianElementsM osc;
        aBrouwerMeanShortToOsculating(bml, *earth, osc);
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
            double tolerance = 1e-14 * (std::abs(oscExpected[i]) + 1.0);
            EXPECT_NEAR(osc[i], oscExpected[i], tolerance) << "i = " << i;
        }
    }
    // case 2
    {
        auto earth = aGetEarth();
        MeanElements mean{7000000., 0.01, 45.0_deg, 0.5, 1.0, 2.0};
        KeplerianElementsM osc;
        aBrouwerMeanShortToOsculating(mean, *earth, osc);
        printf("osc: %s\n", osc.toString().c_str());

        KeplerianElementsM oscExpected{
            7004497.7059686100110412_m, 
            0.0097096346084627,
            45.0185941912498748_deg,
            0.4998555342367294_rad,
            1.0838983636097388_rad,
            1.9160911061870942_rad
        };
        EXPECT_NEAR(osc[0], oscExpected[0], 1e-14 * std::abs(oscExpected[0]));
        EXPECT_NEAR(osc[1], oscExpected[1], 1e-14 * std::abs(oscExpected[1]));
        EXPECT_NEAR(osc[2], oscExpected[2], 1e-14 * std::abs(oscExpected[2]));
        EXPECT_NEAR(osc[3], oscExpected[3], 1e-14 * std::abs(oscExpected[3]));
        EXPECT_NEAR(osc[4], oscExpected[4], 1e-12 * std::abs(oscExpected[4]));
        EXPECT_NEAR(osc[5], oscExpected[5], 1e-13 * std::abs(oscExpected[5]));
    }
    
}

TEST(MeanElementTest, KozaiIzsakMeanToOsculating)
{
    // case 1
    {
        auto earth = aGetEarth();
        MeanElements mean{6678137., 0., 28.5_deg, 0., 0., 0.};
        KeplerianElementsM osc;
        aKozaiIzsakMeanToOsculating(mean, *earth, osc);
        printf("osc: %s\n", osc.toString().c_str());

        KeplerianElementsM oscExpected{
            6680399.8742293147370219,
            0.0012576246561686,
            28.5177951137360814_deg,
            0.0,
            0.0,
            0.0
        };
        for (int i = 0; i < 6; ++i)
        {
            double tolerance = 1e-15 * (std::abs(oscExpected[i]) + 1.0);
            EXPECT_NEAR(osc[i], oscExpected[i], tolerance) << "i = " << i;
        }
    }
    // case 2
    {
        auto earth = aGetEarth();
        MeanElements mean{7000000., 0.01, 45.0_deg, 0.5, 1.0, 2.0};
        KeplerianElementsM osc;
        aKozaiIzsakMeanToOsculating(mean, *earth, osc);
        printf("osc: %s\n", osc.toString().c_str());

        KeplerianElementsM oscExpected{
            7004502.9695776747539639_m,
            0.0097090177079627,
            45.0185930707850659_deg,
            28.6396092356001901_deg,
            1.0838968755823994_rad,
            109.7840824324959925_deg
        };
        for (int i = 0; i < 6; ++i)
        {
            double tolerance = 1e-5 * (std::abs(oscExpected[i]) + 1.0);
            EXPECT_NEAR(osc[i], oscExpected[i], tolerance) << "i = " << i;
        }
    }
}

TEST(MeanElementTest, OsculatingToBrouwerMeanLong)
{
    auto earth = aGetEarth();
    const MeanElements cases[] = {
        {7000000.0, 0.01, 45.0_deg, 0.5, 1.0, 2.0},
        {7000000.0, 0.0, 28.5_deg, 0.0, 0.0, 0.0},
        {7000000.0, 0.001, 28.5_deg, 0.0, 0.0, 0.0},
        {8000000.0, 0.1, 0.0_deg, 0.2, 0.7, 1.3},
        {7500000.0, 0.05, 178.0_deg, 0.5, 1.0, 2.0},
        {20000000.0, 0.7, 120.0_deg, 2.0, 1.0, 0.5},
        {7000000.0, 0.01, 45.0_deg, 3.0, 4.0, 5.0}
    };

    int index = 0;
    for (const auto& mean : cases)
    {
        SCOPED_TRACE(index++);
        KeplerianElementsM osc;
        KeplerianElementsM recoveredMean;
        KeplerianElementsM roundTripOsc;
        ASSERT_EQ(eNoError, aBrouwerMeanLongToOsculating(mean, *earth, osc));
        ASSERT_EQ(eNoError, aOsculatingToBrouwerMeanLong(osc, *earth, recoveredMean));
        expectEquinoctialNear(recoveredMean, mean, 1e-10, "Brouwer long inverse");

        ASSERT_EQ(eNoError, aBrouwerMeanLongToOsculating(recoveredMean, *earth, roundTripOsc));
        expectEquinoctialNear(roundTripOsc, osc, 1e-10, "Brouwer long round trip");
    }
}

TEST(MeanElementTest, OsculatingToBrouwerMeanShort)
{
    auto earth = aGetEarth();
    const MeanElements cases[] = {
        {7000000.0, 0.01, 45.0_deg, 0.5, 1.0, 2.0},
        {7000000.0, 0.0, 28.5_deg, 0.0, 0.0, 0.0},
        {8000000.0, 0.1, 0.0_deg, 0.2, 0.7, 1.3},
        {7500000.0, 0.05, 178.0_deg, 0.5, 1.0, 2.0},
        {20000000.0, 0.7, 120.0_deg, 2.0, 1.0, 0.5},
        {7000000.0, 0.01, 45.0_deg, 3.0, 4.0, 5.0}
    };

    int index = 0;
    for (const auto& mean : cases)
    {
        SCOPED_TRACE(index++);
        KeplerianElementsM osc;
        KeplerianElementsM recoveredMean;
        KeplerianElementsM roundTripOsc;
        ASSERT_EQ(eNoError, aBrouwerMeanShortToOsculating(mean, *earth, osc));
        ASSERT_EQ(eNoError, aOsculatingToBrouwerMeanShort(osc, *earth, recoveredMean));
        expectEquinoctialNear(recoveredMean, mean, 1e-10, "Brouwer short inverse");

        ASSERT_EQ(eNoError, aBrouwerMeanShortToOsculating(recoveredMean, *earth, roundTripOsc));
        expectEquinoctialNear(roundTripOsc, osc, 1e-10, "Brouwer short round trip");
    }
}

TEST(MeanElementTest, OsculatingToBrouwerMeanShortHighEccentricity)
{
    const double eccentricities[] = {0.9899, 0.99, 0.992};
    int index = 0;

    for (const double eccentricity : eccentricities)
    {
        SCOPED_TRACE(index++);
        const MeanElements mean{1e9, eccentricity, 0.0, 0.0, 0.0, 0.0};
        const double j2 = 0.00108263;
        const double re = 6378137.0;

        KeplerianElementsM osc;
        ASSERT_EQ(eNoError, aBrouwerMeanShortToOsculating(mean, j2, re, osc));
        EXPECT_GT(osc.e(), 0.99);

        std::printf("osc: %s\n", osc.toString().c_str());

        KeplerianElementsM recoveredMean;
        ASSERT_EQ(eNoError, aOsculatingToBrouwerMeanShort(osc, j2, re, recoveredMean));
        expectEquinoctialNear(recoveredMean, mean, 1e-10, "Brouwer short inverse high eccentricity");
    }
}

TEST(MeanElementTest, OsculatingToKozaiIzsakMean)
{
    auto earth = aGetEarth();
    const MeanElements cases[] = {
        {7000000.0, 0.01, 45.0_deg, 0.5, 1.0, 2.0},
        {7000000.0, 0.0, 28.5_deg, 0.0, 0.0, 0.0},
        {8000000.0, 0.1, 0.0_deg, 0.2, 0.7, 1.3},
        {7500000.0, 0.05, 178.0_deg, 0.5, 1.0, 2.0},
        {20000000.0, 0.7, 120.0_deg, 2.0, 1.0, 0.5},
        {7000000.0, 0.01, 45.0_deg, 3.0, 4.0, 5.0}
    };

    int index = 0;
    for (const auto& mean : cases)
    {
        SCOPED_TRACE(index++);
        KeplerianElementsM osc;
        KeplerianElementsM recoveredMean;
        KeplerianElementsM roundTripOsc;
        ASSERT_EQ(eNoError, aKozaiIzsakMeanToOsculating(mean, *earth, osc));
        ASSERT_EQ(eNoError, aOsculatingToKozaiIzsakMean(osc, *earth, recoveredMean));
        expectEquinoctialNear(recoveredMean, mean, 1e-10, "Kozai-Izsak inverse");

        ASSERT_EQ(eNoError, aKozaiIzsakMeanToOsculating(recoveredMean, *earth, roundTripOsc));
        expectEquinoctialNear(roundTripOsc, osc, 1e-10, "Kozai-Izsak round trip");
    }
}

GTEST_MAIN()

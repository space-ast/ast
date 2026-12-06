///
/// @file      testHPOP_MarsGRAM.cpp
/// @brief
/// @details
/// @author    axel
/// @date      2026-12-05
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

#include "ast/HPOP.hpp"
#include "ast/HPOPEquation.hpp"
#include "ast/EOP.hpp"
#include "ast/RunTime.hpp"
#include "ast/Test.hpp"
#include "ast/Vector.hpp"
#include "ast/Environment.hpp"
#include "ast/Literals.hpp"

AST_USING_NAMESPACE

class HPOPMarsGRAMTest : public ::testing::Test
{
    void SetUp() override
    {
        aInitialize();
        aDataContext_GetEOP()->unload();  // 卸载EOP数据，确保测试不受EOP修正数据的影响
    }

    void TearDown() override
    {
        aUninitialize();
    }
};

struct MarsGRAMTestParams
{
    std::string model_{};
    Vector3d expectedPos_{};
    Vector3d expectedVel_{};
};

void testMarsGRAM(const MarsGRAMTestParams& params)
{
    if(aIsCI())
        GTEST_SKIP();
    auto mars = aGetMars();
    EXPECT_TRUE(mars!=nullptr);
    auto marsInertial = mars->makeFrameInertial();
    EXPECT_TRUE(marsInertial!=nullptr);

    HPOPForceModel forcemodel;
    forcemodel.useMoonGravity(false);
    forcemodel.gravity().model_ = "MRO110C";
    forcemodel.gravity().maxDegree_ = 4;
    forcemodel.gravity().maxOrder_ = 4;
    forcemodel.setCentralBody(mars);
    forcemodel.useDrag(true);
    forcemodel.drag().atmDensityModel_ = params.model_;
    HPOP propagator;
    errc_t err = propagator.setForceModel(forcemodel);
    EXPECT_EQ(err, 0);
    err = propagator.setPropagationFrame(marsInertial);
    EXPECT_EQ(err, 0);
    auto start = "5 Dec 2026 04:00:00.000000000"_utc;
    auto end = "6 Dec 2026 04:00:00.000000000"_utc;
    Vector3d pos{3.6961900000000000e+06, 0, 0};
    Vector3d vel{0, 2.9914872955700248e+03,  1.6242450775257180e+03};
    
    err = propagator.propagate(start, end, pos, vel);
    EXPECT_EQ(err, 0);
    printf("pos: %s\n", toString(pos).c_str());
    printf("vel: %s\n", toString(vel).c_str());
    auto& posExpected = params.expectedPos_;
    auto& velExpected = params.expectedVel_;

    EXPECT_NEAR(pos[0],  posExpected[0], 3e-4);
    EXPECT_NEAR(pos[1],  posExpected[1], 3e-4);
    EXPECT_NEAR(pos[2],  posExpected[2], 3e-4);
    EXPECT_NEAR(vel[0],  velExpected[0], 3e-7);
    EXPECT_NEAR(vel[1],  velExpected[1], 3e-7);
    EXPECT_NEAR(vel[2],  velExpected[2], 3e-7);
}

TEST_F(HPOPMarsGRAMTest, MarsGRAM2010)
{
    MarsGRAMTestParams params;
    params.model_ = "MarsGRAM2010";
    params.expectedPos_ = {
        -5.3939693724311132e+05, -3.1928694733391800e+06, -1.7543368080097379e+06
    };
    params.expectedVel_ = {
        3.3627448493097122e+03, -5.8575500588441673e+02,  7.4912047634798995e+00
    };
    testMarsGRAM(params);
}

TEST_F(HPOPMarsGRAMTest, MarsGRAM2005)
{
    MarsGRAMTestParams params;
    params.model_ = "MarsGRAM2005";

    params.expectedPos_ = {
        -5.3944898812344554e+05, -3.1928609940126594e+06, -1.7543372460338080e+06
    };
    params.expectedVel_ = {
        3.3627375237008782e+03, -5.8579719513214900e+02,  7.4678146687151070e+00
    };
    testMarsGRAM(params);
}

TEST_F(HPOPMarsGRAMTest, MarsGRAM2001)
{
    MarsGRAMTestParams params;
    params.model_ = "MarsGRAM2001";
    params.expectedPos_ = {
        -5.3939735186843621e+05, -3.1928694504779316e+06, -1.7543368350667199e+06
    };
    params.expectedVel_ = {
        3.3627447555067079e+03, -5.8575527424001700e+02,  7.4910526614463180e+00
    };
    testMarsGRAM(params);
}


TEST_F(HPOPMarsGRAMTest, MarsGRAM2000)
{
    MarsGRAMTestParams params;
    params.model_ = "MarsGRAM2000";

    params.expectedPos_ = {
        -5.3938453591250337e+05, -3.1928715527181174e+06, -1.7543367349741999e+06
    };
    params.expectedVel_ = {
        3.3627465458913566e+03, -5.8574486837461427e+02,  7.4968202431463880e+00
    };
    testMarsGRAM(params);
}

TEST_F(HPOPMarsGRAMTest, MarsGRAM3_7)
{
    MarsGRAMTestParams params;
    params.model_ = "MarsGRAM3.7";

    params.expectedPos_ = {
        -5.3933707423930196e+05, -3.1928794140956565e+06, -1.7543364057152043e+06 
    };
    params.expectedVel_ = {
        3.3627531329382909e+03, -5.8570610489488206e+02,  7.5182991670981636e+00
    };
    testMarsGRAM(params);
}


GTEST_MAIN()




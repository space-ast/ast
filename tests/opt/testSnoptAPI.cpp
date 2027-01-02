/// @file      testSnoptAPI.cpp
/// @brief     
/// @details   ~
/// @author    axel
/// @date      28.11.2025
/// @copyright 版权所有 (C) 2025-present, ast项目.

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
 
 


#include "ast/AstTestMacro.h"
#include "ast/SnoptAPI.hpp"

AST_USING_NAMESPACE

TEST(SnoptAPI, BasicUsage)
{
    aSnopt_Unload();
    EXPECT_EQ(aSnopt_Get(), nullptr);

    auto api = aSnopt_Load(AST_LIB_LINKNAME("AstMock"));
    ASSERT_NE(api, nullptr);
    EXPECT_TRUE(api->isLoaded());
    EXPECT_EQ(aSnopt_Get(), api);
    EXPECT_EQ(aSnopt_Find(), api);
    EXPECT_EQ(api->load(), eNoError);

    const auto snseti = api->snseti_;
    ASSERT_NE(snseti, nullptr);

    // 已加载时再次显式加载不能替换或释放现有库
    EXPECT_EQ(aSnopt_Load(AST_LIB_LINKNAME("AstMock")), api);
    EXPECT_TRUE(api->isLoaded());
    EXPECT_EQ(api->snseti_, snseti);

    // 加载另一个库的请求被忽略，现有函数表保持可用
    EXPECT_EQ(aSnopt_Load(AST_LIB_LINKNAME("AstUtil")), api);
    EXPECT_TRUE(api->isLoaded());
    EXPECT_EQ(api->snseti_, snseti);
    EXPECT_EQ(aSnopt_Find(), api);

    EXPECT_EQ(api->load("missing_snopt_library_for_test"), eNoError);
    EXPECT_TRUE(api->isLoaded());
    EXPECT_EQ(api->snseti_, snseti);

    aSnopt_Unload();
    EXPECT_FALSE(api->isLoaded());
    EXPECT_EQ(aSnopt_Get(), nullptr);

    // 卸载后非法库缺少 SNOPT 符号，加载失败且不提交函数表
    EXPECT_EQ(aSnopt_Load(AST_LIB_LINKNAME("AstUtil")), nullptr);
    EXPECT_FALSE(api->isLoaded());
    EXPECT_EQ(api->load("missing_snopt_library_for_test"), eError);
    EXPECT_FALSE(api->isLoaded());

    EXPECT_EQ(aSnopt_Load(AST_LIB_LINKNAME("AstMock")), api);
    EXPECT_TRUE(api->isLoaded());
    aSnopt_Unload();
}

GTEST_MAIN()

/// @file      testPropertyObjectList.cpp
/// @brief     PropertyObjectList 的行覆盖率补全测试
/// @details   覆盖数值接口的拒绝分支、空回调、元素获取失败、越界与非法元素等路径
/// @author    axel
/// @date      2026-11-30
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

#include "ast/PropertyObjectList.hpp"
#include "ast/Property.hpp"
#include "ast/Sequence.hpp"
#include "ast/Stop.hpp"
#include "ast/Class.hpp"
#include "ast/Span.hpp"
#include "ast/Test.h"

#include <string>
#include <vector>

AST_USING_NAMESPACE

namespace
{

/// @brief 用自定义回调驱动 PropertyObjectList 的测试状态
struct ListState
{
    std::vector<Object*> items;   ///< 当前元素
    size_t lastPos{0};            ///< 最近一次替换的位置
    size_t lastCount{0};          ///< 最近一次替换删除的个数
    size_t lastSize{0};           ///< 最近一次替换新增的个数
    size_t replaceCalls{0};       ///< 替换调用次数
    int failIndex{-1};            ///< 获取该索引元素时返回失败
};

size_t testGetSize(const void* container)
{
    return static_cast<const ListState*>(container)->items.size();
}

errc_t testGetItem(const void* container, size_t index, Object*& value)
{
    const auto* state = static_cast<const ListState*>(container);
    if(state->failIndex >= 0 && index == static_cast<size_t>(state->failIndex))
    {
        value = nullptr;
        return eErrorOutOfRange;
    }
    value = state->items[index];
    return eNoError;
}

errc_t testReplaceItems(void* container, size_t pos, size_t count, Object** newItems, size_t size)
{
    auto* state = static_cast<ListState*>(container);
    state->lastPos = pos;
    state->lastCount = count;
    state->lastSize = size;
    ++state->replaceCalls;
    state->items.erase(state->items.begin() + pos, state->items.begin() + pos + count);
    state->items.insert(state->items.begin() + pos, newItems, newItems + size);
    return eNoError;
}

/// @brief 取 Sequence 的 Commands 属性
PropertyObjectList* getCommandsProperty()
{
    Property* property = Sequence::StaticType()->getProperty("Commands");
    if(!property)
        return nullptr;
    return dynamic_cast<PropertyObjectList*>(property);
}

} // namespace


/// 空回调时各接口返回未实现，而不是崩溃
TEST(PropertyObjectList, NullCallbacks)
{
    PropertyObjectList list(nullptr, nullptr, nullptr, nullptr);
    Sequence sequence;

    EXPECT_EQ(list.getSize(&sequence), 0u);

    Object* item = nullptr;
    EXPECT_NE(list.getItem(&sequence, 0, item), eNoError);
    EXPECT_EQ(item, nullptr);

    EXPECT_NE(list.setItems(&sequence, Span<Object*>()), eNoError);
    EXPECT_NE(list.clearItems(&sequence), eNoError);

    // 空回调下追加元素会走到替换函数并失败
    Sequence other;
    EXPECT_NE(list.appendItem(&sequence, &other), eNoError);
}

/// 对象列表不接受数值、字符串等标量接口
TEST(PropertyObjectList, ScalarAccessorsRejected)
{
    Sequence sequence;
    auto* list = getCommandsProperty();
    ASSERT_NE(list, nullptr);

    double doubleValue = 0.0;
    EXPECT_NE(list->getValueDouble(&sequence, doubleValue), eNoError);
    EXPECT_NE(list->setValueDouble(&sequence, 1.0), eNoError);

    int intValue = 0;
    EXPECT_NE(list->getValueInt(&sequence, intValue), eNoError);
    EXPECT_NE(list->setValueInt(&sequence, 1), eNoError);

    bool boolValue = false;
    EXPECT_NE(list->getValueBool(&sequence, boolValue), eNoError);
    EXPECT_NE(list->setValueBool(&sequence, true), eNoError);

    std::string text;
    EXPECT_NE(list->setValueString(&sequence, "x"), eNoError);

    EXPECT_EQ(list->getValueType(), EValueType::eObjectList);
}

/// 列表的文本表示按逗号拼接各元素
TEST(PropertyObjectList, ValueString)
{
    Sequence sequence;
    auto* list = getCommandsProperty();
    ASSERT_NE(list, nullptr);

    std::string text;
    ASSERT_EQ(list->getValueString(&sequence, text), eNoError);
    EXPECT_TRUE(text.empty());

    auto* first = new Stop();
    first->setName("first");
    sequence.addCommand(first);
    auto* second = new Stop();
    second->setName("second");
    sequence.addCommand(second);

    ASSERT_EQ(list->getValueString(&sequence, text), eNoError);
    EXPECT_TRUE(text.find(",") != std::string::npos);
}

/// 越界索引与非法元素都要被拒绝
TEST(PropertyObjectList, InvalidInput)
{
    Sequence sequence;
    auto* list = getCommandsProperty();
    ASSERT_NE(list, nullptr);

    auto* command = new Stop();
    sequence.addCommand(command);

    Object* item = nullptr;
    EXPECT_NE(list->getItem(&sequence, 5, item), eNoError);
    EXPECT_NE(list->setItem(&sequence, 5, command), eNoError);
    EXPECT_NE(list->insertItem(&sequence, 5, command), eNoError);
    EXPECT_NE(list->removeItem(&sequence, 5), eNoError);

    // 空元素
    EXPECT_NE(list->appendItem(&sequence, nullptr), eNoError);

    // 元素类型不符：以 Sequence 为元素类型的列表不接受命令
    ListState state;
    PropertyObjectList typed(testGetSize, testGetItem, testReplaceItems, Sequence::StaticType());
    HMissionCommand stop(new Stop());
    EXPECT_NE(typed.appendItem(&state, stop.get()), eNoError);

    Object* items[] = {stop.get()};
    EXPECT_NE(typed.setItems(&state, Span<Object*>(items)), eNoError);
}

/// 通过属性接口可以把命令从一个序列搬到另一个序列
TEST(PropertyObjectList, MoveCommandBetweenSequences)
{
    Sequence from;
    Sequence to;
    auto* list = getCommandsProperty();
    ASSERT_NE(list, nullptr);

    auto* command = new Stop();
    from.addCommand(command);
    auto* replaced = new Stop();
    to.addCommand(replaced);

    Object* items[] = {command};
    ASSERT_EQ(list->setItems(&to, Span<Object*>(items)), eNoError);
    EXPECT_EQ(list->getSize(&to), 1u);
    EXPECT_EQ(list->getSize(&from), 0u);

    Object* item = nullptr;
    ASSERT_EQ(list->getItem(&to, 0, item), eNoError);
    EXPECT_EQ(item, command);
}

/// 自定义回调下校验各操作的替换语义
TEST(PropertyObjectList, CustomCallbacks)
{
    // Object 的析构函数是 protected，列表元素用栈上的 Sequence 充当
    Sequence itemA;
    Sequence itemB;
    Sequence itemC;
    Sequence itemD;

    ListState state;
    state.items = {&itemA, &itemB};
    PropertyObjectList list(testGetSize, testGetItem, testReplaceItems, nullptr);

    EXPECT_EQ(list.getSize(&state), 2u);

    Object* item = nullptr;
    ASSERT_EQ(list.getItem(&state, 1, item), eNoError);
    EXPECT_EQ(item, state.items[1]);

    std::vector<Object*> items;
    ASSERT_EQ(list.getItems(&state, items), eNoError);
    EXPECT_EQ(items.size(), 2u);

    // 单点替换
    ASSERT_EQ(list.setItem(&state, 1, &itemC), eNoError);
    EXPECT_EQ(state.lastPos, 1u);
    EXPECT_EQ(state.lastCount, 1u);
    EXPECT_EQ(state.lastSize, 1u);
    EXPECT_EQ(state.items.size(), 2u);

    // 插入
    ASSERT_EQ(list.insertItem(&state, 0, &itemD), eNoError);
    EXPECT_EQ(state.lastPos, 0u);
    EXPECT_EQ(state.lastCount, 0u);
    EXPECT_EQ(state.items.size(), 3u);

    // 追加
    ASSERT_EQ(list.appendItem(&state, &itemA), eNoError);
    EXPECT_EQ(state.lastPos, 3u);
    EXPECT_EQ(state.items.size(), 4u);

    // 删除
    ASSERT_EQ(list.removeItem(&state, 0), eNoError);
    EXPECT_EQ(state.lastCount, 1u);
    EXPECT_EQ(state.lastSize, 0u);
    EXPECT_EQ(state.items.size(), 3u);

    // 清空
    ASSERT_EQ(list.clearItems(&state), eNoError);
    EXPECT_TRUE(state.items.empty());

    // 空元素在文本表示中写成 null
    state.items = {&itemA, nullptr};
    std::string text;
    ASSERT_EQ(list.getValueString(&state, text), eNoError);
    EXPECT_TRUE(text.find("null") != std::string::npos);

    // 元素获取失败时，整体读取失败并清空结果
    state.failIndex = 1;
    text.clear();
    EXPECT_NE(list.getValueString(&state, text), eNoError);
    items.clear();
    EXPECT_NE(list.getItems(&state, items), eNoError);
    EXPECT_TRUE(items.empty());
}


GTEST_MAIN()

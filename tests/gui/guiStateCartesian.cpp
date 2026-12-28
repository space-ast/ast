///
/// @file      guiStateCartesian.cpp
/// @brief     测试 UiStateCartesian 界面
/// @details   测试内容：
///            1. 界面能成功渲染：控件可见、尺寸有效，显示值来自内核
///            2. 修改输入框（回车/失焦提交）后，值能写回内核 StateCartesian
///            3. 点击"确定"按钮后，内核值与界面值保持一致
///            4. 运行事件循环
/// @author    axel
/// @date      2026-03-28
/// @copyright 版权所有 (C) 2026-present, ast项目.
///
/// SpaceAST项目（https://github.com/space-ast/ast）
/// 本项目基于 Apache 2.0 开源许可证分发。
/// 您可在遵守许可证条款的前提下使用、修改和分发本软件。
/// 许可证全文请见：
/// 
///    http://www.apache.org/licenses/LICENSE-2.0
/// 
/// 重要须知：
/// 软件按"现有状态"提供，无任何明示或暗示的担保条件。
/// 除非法律要求或书面同意，作者与贡献者不承担任何责任。
/// 使用本软件所产生的风险，需由您自行承担。

#ifdef AST_WITH_QT

#include "ast/Test.h"
#include "ast/UiStateCartesian.hpp"
#include "ast/UiQuantity.hpp"
#include "ast/UiTimePoint.hpp"
#include "ast/StateCartesian.hpp"
#include "ast/TimePoint.hpp"
#include "ast/FrameICRF.hpp"

#include <QApplication>
#include <QDebug>
#include <QFocusEvent>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMainWindow>
#include <QPixmap>
#include <QPushButton>
#include <QString>
#include <QTimer>
#include <QVBoxLayout>
#include <QWidget>

#include <string>
#include <vector>

AST_USING_NAMESPACE

namespace {

/// @brief 模拟用户按下回车
/// @details QLineEdit 收到回车后发出 editingFinished，
///          UiQuantity/UiTimePoint 在该信号里解析文本并提交值
void pressReturn(QWidget* edit)
{
    QKeyEvent press(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier);
    QApplication::sendEvent(edit, &press);
    QKeyEvent release(QEvent::KeyRelease, Qt::Key_Return, Qt::NoModifier);
    QApplication::sendEvent(edit, &release);
}

/// @brief 模拟输入框失去焦点
/// @details 真实使用中点击其它控件（如"确定"按钮）时由 Qt 自动发出，
///          输入框会在这时提交文本
void sendFocusOut(QWidget* edit)
{
    QFocusEvent focusOut(QEvent::FocusOut, Qt::MouseFocusReason);
    QApplication::sendEvent(edit, &focusOut);
}

/// @brief 按 objectName 查找控件
/// @details objectName 是界面与外部（自动化测试、UI Pilot）之间的稳定契约，
///          因此这里不依赖布局行号、控件嵌套层级等内部实现
template <typename T>
T* findField(QWidget* ui, const char* name)
{
    return ui->findChild<T*>(QString::fromLatin1(name));
}

} // namespace

/// @brief UiStateCartesian 测试夹具
/// @details 每个用例都新建一套内核状态与界面窗口，用例之间互不影响
class UiStateCartesianTest : public ::testing::Test
{
protected:
    /// @brief 一个数量输入框及其在内核中的初始值
    struct QuantityView
    {
        const char* name;
        UiQuantity* edit;
        double expectedSI;
    };

    void SetUp() override
    {
        // ---- 内核状态：填入一组已知值 ----
        state_ = StateCartesian::New();
        state_->setX(1.0e7);
        state_->setY(2.0e7);
        state_->setZ(3.0e7);
        state_->setVx(1000.0);
        state_->setVy(2000.0);
        state_->setVz(3000.0);
        epoch0_ = "2026-01-01 00:00:00"_utc;
        state_->setStateEpoch(epoch0_);

        // 给状态一个具名参考系，验证界面能否显示内核里的坐标系
        frame_ = new FrameICRF();
        frame_->setName("Earth ICRF");
        state_->setFrame(frame_);

        // ---- 界面窗口：编辑器 + 模拟对话框的"确定"按钮 ----
        window_ = new QMainWindow();
        auto* central = new QWidget(window_);
        auto* layout = new QVBoxLayout(central);

        ui_ = new UiStateCartesian(central);
        layout->addWidget(ui_);

        okButton_ = new QPushButton(QStringLiteral("确定"), central);
        layout->addWidget(okButton_);
        QObject::connect(okButton_, &QPushButton::clicked, ui_, &UiStateCartesian::apply);

        QObject::connect(ui_, &UiStateCartesian::stateCartesianChanged,
                         [this](StateCartesian* changed) {
                             ++changedCount_;
                             lastChanged_ = changed;
                         });

        ui_->setStateCartesian(state_);

        window_->setCentralWidget(central);
        window_->setWindowTitle(QStringLiteral("UiStateCartesian Test"));
        window_->resize(800, 400);
        window_->show();
        QApplication::processEvents();  // 处理窗口显示、布局、绘制等事件

        // ---- 按 objectName 取控件 ----
        epochEdit_ = findField<UiTimePoint>(ui_, "epochEdit");
        frameEdit_ = findField<QLineEdit>(ui_, "frameEdit");
        frameButton_ = findField<QPushButton>(ui_, "frameSelectBtn");
        posXEdit_ = findField<UiQuantity>(ui_, "posXEdit");
        posYEdit_ = findField<UiQuantity>(ui_, "posYEdit");
        posZEdit_ = findField<UiQuantity>(ui_, "posZEdit");
        velXEdit_ = findField<UiQuantity>(ui_, "velXEdit");
        velYEdit_ = findField<UiQuantity>(ui_, "velYEdit");
        velZEdit_ = findField<UiQuantity>(ui_, "velZEdit");

        ASSERT_NE(nullptr, epochEdit_) << "找不到控件 epochEdit";
        ASSERT_NE(nullptr, frameEdit_) << "找不到控件 frameEdit";
        ASSERT_NE(nullptr, frameButton_) << "找不到控件 frameSelectBtn";
        ASSERT_NE(nullptr, posXEdit_) << "找不到控件 posXEdit";
        ASSERT_NE(nullptr, posYEdit_) << "找不到控件 posYEdit";
        ASSERT_NE(nullptr, posZEdit_) << "找不到控件 posZEdit";
        ASSERT_NE(nullptr, velXEdit_) << "找不到控件 velXEdit";
        ASSERT_NE(nullptr, velYEdit_) << "找不到控件 velYEdit";
        ASSERT_NE(nullptr, velZEdit_) << "找不到控件 velZEdit";
    }

    void TearDown() override
    {
        // 先销毁界面（其中持有内核对象的裸指针），再销毁内核对象
        delete window_;
        window_ = nullptr;
        ui_ = nullptr;
        okButton_ = nullptr;
        epochEdit_ = nullptr;
        frameEdit_ = nullptr;
        frameButton_ = nullptr;
        posXEdit_ = nullptr;
        posYEdit_ = nullptr;
        posZEdit_ = nullptr;
        velXEdit_ = nullptr;
        velYEdit_ = nullptr;
        velZEdit_ = nullptr;

        delete state_;
        state_ = nullptr;
        frame_ = nullptr;
        lastChanged_ = nullptr;
        changedCount_ = 0;
    }

    /// @brief 界面上 6 个数量输入框及其在内核中的初始值
    std::vector<QuantityView> quantityViews() const
    {
        return {
            {"位置X", posXEdit_, 1.0e7},
            {"位置Y", posYEdit_, 2.0e7},
            {"位置Z", posZEdit_, 3.0e7},
            {"速度X", velXEdit_, 1000.0},
            {"速度Y", velYEdit_, 2000.0},
            {"速度Z", velZEdit_, 3000.0},
        };
    }

    /// @brief 输入文本并回车提交
    static void typeInto(QLineEdit* edit, const char* text)
    {
        edit->setText(QString::fromUtf8(text));
        pressReturn(edit);
    }

    /// @brief 输入文本并让输入框失焦提交（模拟点击其它控件）
    static void typeThenFocusOut(QLineEdit* edit, const char* text)
    {
        edit->setText(QString::fromUtf8(text));
        sendFocusOut(edit);
    }

    QMainWindow* window_{nullptr};
    UiStateCartesian* ui_{nullptr};
    QPushButton* okButton_{nullptr};
    StateCartesian* state_{nullptr};
    FrameICRF* frame_{nullptr};
    TimePoint epoch0_{};

    UiTimePoint* epochEdit_{nullptr};
    QLineEdit* frameEdit_{nullptr};
    QPushButton* frameButton_{nullptr};
    UiQuantity* posXEdit_{nullptr};
    UiQuantity* posYEdit_{nullptr};
    UiQuantity* posZEdit_{nullptr};
    UiQuantity* velXEdit_{nullptr};
    UiQuantity* velYEdit_{nullptr};
    UiQuantity* velZEdit_{nullptr};

    int changedCount_{0};
    StateCartesian* lastChanged_{nullptr};
};

TEST_F(UiStateCartesianTest, RendersWidgetsAndKernelValues)
{
    EXPECT_TRUE(window_->isVisible());
    EXPECT_TRUE(ui_->isVisible());
    EXPECT_GT(ui_->width(), 0);
    EXPECT_GT(ui_->height(), 0);
    EXPECT_EQ(state_, ui_->getStateCartesian());
    EXPECT_TRUE(okButton_->isVisible());
    EXPECT_GT(okButton_->width(), 0);

    EXPECT_TRUE(epochEdit_->isVisible());
    EXPECT_TRUE(frameEdit_->isVisible());
    EXPECT_TRUE(frameEdit_->isReadOnly());
    EXPECT_GT(frameEdit_->width(), 0);
    EXPECT_TRUE(frameButton_->isVisible());
    EXPECT_GT(frameButton_->width(), 0);

    // 只确认标签都显示出来了，不校验标签与控件的行列对应关系
    int visibleLabels = 0;
    for (auto* label : ui_->findChildren<QLabel*>()) {
        if (label->isVisible() && !label->text().isEmpty()) {
            ++visibleLabels;
        }
    }
    EXPECT_GE(visibleLabels, 8) << "界面应显示历元、坐标系和 6 个数据行的标签";

    // 输入框显示的值应当来自内核
    for (const auto& field : quantityViews()) {
        SCOPED_TRACE(std::string("field: ") + field.name);
        EXPECT_TRUE(field.edit->isVisible());
        EXPECT_GT(field.edit->width(), 0);
        EXPECT_FALSE(field.edit->text().isEmpty());
        EXPECT_DOUBLE_EQ(field.expectedSI, field.edit->getValueSI());
    }

    EXPECT_NEAR(0.0,
                epochEdit_->getTimePoint().durationFrom(state_->getStateEpoch_TimePoint()),
                1e-3);
    EXPECT_EQ(frame_->getRepresentation(), frameEdit_->text().toStdString());

    // 离屏绘制一次，确认界面能正常走完 paint 流程
    EXPECT_FALSE(ui_->grab().isNull()) << "界面应能离屏绘制";
}

TEST_F(UiStateCartesianTest, RefreshUiFollowsKernel)
{
    state_->setX(2.5e7);
    state_->setVy(2500.0);

    TimePoint epoch1 = "2027-06-01 12:00:00"_utc;
    state_->setStateEpoch(epoch1);

    ui_->refreshUi();

    EXPECT_DOUBLE_EQ(2.5e7, posXEdit_->getValueSI());
    EXPECT_DOUBLE_EQ(2500.0, velYEdit_->getValueSI());
    EXPECT_NEAR(0.0, epochEdit_->getTimePoint().durationFrom(epoch1), 1e-3);
}

TEST_F(UiStateCartesianTest, EditingFieldsWritesKernel)
{
    const int changedBefore = changedCount_;

    typeInto(posXEdit_, "1234000 m");
    typeInto(posYEdit_, "20000 km");
    typeInto(posZEdit_, "3456 km");
    typeInto(velXEdit_, "1234 m/s");
    typeInto(velYEdit_, "2.5 km/s");
    typeInto(velZEdit_, "3456 m/s");

    EXPECT_DOUBLE_EQ(1234000.0, state_->x());
    EXPECT_DOUBLE_EQ(2.0e7, state_->y()) << "km 输入应换算成 SI 单位";
    EXPECT_DOUBLE_EQ(3456000.0, state_->z()) << "km 输入应换算成 SI 单位";
    EXPECT_DOUBLE_EQ(1234.0, state_->vx());
    EXPECT_DOUBLE_EQ(2500.0, state_->vy()) << "km/s 输入应换算成 SI 单位";
    EXPECT_DOUBLE_EQ(3456.0, state_->vz());

    TimePoint epochInput = "2027-01-01 00:00:00"_utc;
    typeInto(epochEdit_, "2027-01-01 00:00:00 UTC");
    EXPECT_NEAR(0.0, state_->getStateEpoch_TimePoint().durationFrom(epochInput), 1e-3);

    EXPECT_GE(changedCount_, changedBefore + 7) << "每次编辑都应发出 stateCartesianChanged 信号";
    EXPECT_EQ(state_, lastChanged_);
}

TEST_F(UiStateCartesianTest, InvalidInputIsRejected)
{
    typeInto(posXEdit_, "abc");
    EXPECT_DOUBLE_EQ(1.0e7, state_->x()) << "无法解析的文本不应写入内核";
    EXPECT_FALSE(posXEdit_->styleSheet().isEmpty()) << "错误输入应显示错误样式";

    typeInto(posXEdit_, "10000000 m");
    EXPECT_TRUE(posXEdit_->styleSheet().isEmpty()) << "输入恢复正常后应清除错误样式";
    EXPECT_DOUBLE_EQ(1.0e7, state_->x());

    // 缺少单位：量纲不匹配，同样不应写入
    typeInto(posYEdit_, "1234");
    EXPECT_DOUBLE_EQ(2.0e7, state_->y()) << "缺少单位的输入不应写入内核";
    EXPECT_FALSE(posYEdit_->styleSheet().isEmpty());
}

TEST_F(UiStateCartesianTest, ConfirmButtonAppliesUiValues)
{
    ui_->refreshUi();

    // 模拟用户逐项输入，随后焦点移向"确定"按钮（输入框失焦并提交文本）
    typeThenFocusOut(posXEdit_, "4.5e6 m");
    typeThenFocusOut(posYEdit_, "5.5e6 m");
    typeThenFocusOut(posZEdit_, "6.5e6 m");
    typeThenFocusOut(velXEdit_, "1111 m/s");
    typeThenFocusOut(velYEdit_, "2222 m/s");
    typeThenFocusOut(velZEdit_, "3333 m/s");

    EXPECT_DOUBLE_EQ(4.5e6, posXEdit_->getValueSI()) << "失焦后输入文本应提交到控件";

    TimePoint epoch2 = "2028-03-01 00:00:00"_utc;
    typeThenFocusOut(epochEdit_, "2028-03-01 00:00:00 UTC");

    // 故意把内核改乱，确认"确定"按钮确实用界面值覆盖了内核
    state_->setX(-1.0);
    state_->setVy(-2.0);
    state_->setStateEpoch(epoch0_);

    const int changedBefore = changedCount_;
    okButton_->click();

    EXPECT_DOUBLE_EQ(4.5e6, state_->x());
    EXPECT_DOUBLE_EQ(5.5e6, state_->y());
    EXPECT_DOUBLE_EQ(6.5e6, state_->z());
    EXPECT_DOUBLE_EQ(1111.0, state_->vx());
    EXPECT_DOUBLE_EQ(2222.0, state_->vy());
    EXPECT_DOUBLE_EQ(3333.0, state_->vz());
    EXPECT_NEAR(0.0, state_->getStateEpoch_TimePoint().durationFrom(epoch2), 1e-3);
    EXPECT_GT(changedCount_, changedBefore) << "点击确定应发出 stateCartesianChanged 信号";
    EXPECT_EQ(state_, lastChanged_);
}

TEST_F(UiStateCartesianTest, EventLoop)
{
    QObject::connect(ui_, &UiStateCartesian::stateCartesianChanged,[](StateCartesian* newState) 
    {
        if (newState) 
        {
            qDebug() << "StateCartesian Changed:" 
                     << newState->x() << newState->y()<< newState->z() 
                     << newState->vx() << newState->vy()<< newState->vz();
        }
    });

    QObject::connect(okButton_, &QPushButton::clicked, okButton_, [this]() {
        StateCartesian* updatedState = ui_->getStateCartesian();
        if (updatedState) 
        {
            qDebug() << "Updated StateCartesian:";
            qDebug() << "X:" << updatedState->x();
            qDebug() << "Y:" << updatedState->y();
            qDebug() << "Z:" << updatedState->z();
            qDebug() << "Vx:" << updatedState->vx();
            qDebug() << "Vy:" << updatedState->vy();
            qDebug() << "Vz:" << updatedState->vz();
        }
    });

    EXPECT_EQ(0, QApplication::exec());
}

/// @brief 测试入口
/// @details QApplication 放在 main 的栈上，保证其在 main 返回时就被销毁，
///          早于各种静态对象（含 Qt 自己的）的析构，避免退出阶段崩溃
int main(int argc, char** argv)
{
    std::printf("Running main() from %s\n", __FILE__);
    QApplication app(argc, argv);
    testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}

#else
#include <stdio.h>
int main(){
    puts("没有启用Qt库");
    return 0;
}
#endif

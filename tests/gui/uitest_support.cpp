///
/// @file      uitest_support.cpp
/// @brief     GUI 测试相关支撑逻辑
/// @details   当设置环境变量 AST_GUI_TEST_AUTO_QUIT 时，在 QApplication 构造完成、
///            事件循环启动后，等界面初始化期间投递的事件（布局、绘制等）处理完就自动退出，
///            从而可以在无显示器的环境（CI）里以离屏(offscreen)方式自动跑完界面构建流程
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

#ifdef AST_WITH_QT

#include <QCoreApplication>
#include <QEvent>
#include <QObject>
#include <QTimer>


/// 用于判断"事件队列已排空"的自定义事件
const QEvent::Type kDrainEvent = static_cast<QEvent::Type>(QEvent::User + 0x5A);

/// @brief 辅助类，用于接收排空标记事件，连续几轮都没有别的待处理事件后退出事件循环
/// @details 
/// 界面显示后 Qt 会投递一系列事件（布局、绘制等），这些事件可能互相触发、一轮处理不完
/// 这里利用事件优先级做"排空"判断：
/// - 标记事件用 LowEventPriority 投递，会排在当前所有普通事件之后
/// - 收到标记事件后先不退出，而是再投递一个标记，给新产生的普通事件留出处理机会
/// - 连续几轮都走到标记事件，说明界面启动产生的事件已经处理完，此时退出
/// 其退出时机由实际的事件处理进度决定，而不是固定的毫秒数
class DrainQuitReceiver : public QObject
{
public:
    /// @param rounds 连续排空的轮数
    explicit DrainQuitReceiver(int rounds)
        : QObject(QCoreApplication::instance()), roundsLeft_(rounds)
    {
    }

    bool event(QEvent* event) override
    {
        if (event->type() != kDrainEvent) {
            return QObject::event(event);
        }
        if (--roundsLeft_ > 0) {
            postDrainEvent();
        } else {
            QCoreApplication::quit();
        }
        return true;
    }

    /// 投递一个低优先级的排空标记事件
    void postDrainEvent()
    {
        QCoreApplication::postEvent(this, new QEvent(kDrainEvent), Qt::LowEventPriority);
    }

private:
    int roundsLeft_;
};

/// @brief 事件循环启动后按事件处理进度自动退出
void aGuiTestAutoQuit()
{
    if (qgetenv("AST_GUI_TEST_AUTO_QUIT").isEmpty()) {
        return;
    }

    // 连续 n 轮处理完所有待处理事件后再退出，留给界面首轮布局/绘制足够的机会
    const int rounds = 5;
    auto* receiver = new DrainQuitReceiver(rounds);
    
    // 这里事件循环还未开始运行，先用一个零延时定时器等到事件循环真正启动
    // 此时界面已经构建/显示完毕，再投递排空标记，避免该事件插入到界面相关事件前面
    QTimer::singleShot(0, receiver, [receiver]() {
        receiver->postDrainEvent();
    });
}

// QCoreApplication 构造完成时回调 aGuiTestAutoQuit()
Q_COREAPP_STARTUP_FUNCTION(aGuiTestAutoQuit)




#endif // AST_WITH_QT

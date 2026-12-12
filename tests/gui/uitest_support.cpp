///
/// @file      uitest_support.cpp
/// @brief     GUI 测试相关支撑逻辑
/// @details   当设置环境变量 AST_GUI_TEST_AUTO_QUIT 时，
///            在 QApplication 构造完成后监听事件循环的空闲状态：
///            界面初始化期间投递的事件（布局、绘制等）处理完、事件循环即将阻塞等待新事件时自动退出，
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

#include <QAbstractEventDispatcher>
#include <QCoreApplication>
#include <QObject>

/// @brief 事件循环空闲时退出事件循环
/// @details
/// 监听事件分发器的 aboutToBlock 信号，它只在事件循环处理完所有待处理事件、即将阻塞等待新事件时发出，
/// 此时界面初始化产生的布局、绘制等事件都已经处理完，退出事件循环即可
///
/// QCoreApplication::processEvents() 处理事件时不会阻塞，因此不会触发该信号
void aGuiTestAutoQuit()
{
    if (qgetenv("AST_GUI_TEST_AUTO_QUIT").isEmpty()) {
        return;
    }

    QAbstractEventDispatcher* dispatcher = QAbstractEventDispatcher::instance();
    if (!dispatcher) {
        return;
    }

    // 用 receiver 作为上下文对象，随 QApplication 一起销毁
    auto* receiver = new QObject(QCoreApplication::instance());
    QObject::connect(dispatcher, &QAbstractEventDispatcher::aboutToBlock, receiver, []() {
        QCoreApplication::quit();
    });
}

// QCoreApplication 构造完成时回调 aGuiTestAutoQuit()
Q_COREAPP_STARTUP_FUNCTION(aGuiTestAutoQuit)

#endif // AST_WITH_QT

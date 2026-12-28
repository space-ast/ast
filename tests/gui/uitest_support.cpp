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

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <thread>

namespace {

/// @brief 兜底超时时间（秒）
constexpr int kAutoQuitTimeoutSeconds = 45;

/// @brief 启动兜底超时看门狗
/// @details
/// 用独立线程计时，到期仍未退出就打印原因并直接结束进程
/// 结束进程用 _Exit() 而不是 exit()：跳过静态析构、atexit 回调与泄漏检查，
/// 避免在状态可能已损坏时再去跑清理逻辑，把超时误报成内存泄漏或缺页错误
void startAutoQuitWatchdog()
{
    std::thread([]() {
        std::this_thread::sleep_for(std::chrono::seconds(kAutoQuitTimeoutSeconds));
        std::fputs("[gui test] 界面测试超过超时时间仍未退出，强制结束进程\n", stderr);
        std::fflush(stderr);
        std::_Exit(2);
    }).detach();
}

} // namespace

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

    startAutoQuitWatchdog();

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


// 第三方库的泄漏与测试代码无关，用默认抑制列表屏蔽：
//   * fontconfig / Qt 在进程退出时不会释放自身的单例
//   * Qt 的平台与插件库（libqoffscreen、libqsvgicon 等）同样如此，
//     它们按插件名而不是 libQt 前缀命名，需要单独列出
// 被测代码自身的泄漏不在此列，仍会被 LeakSanitizer 报出来
extern "C" const char *__lsan_default_suppressions() {
    return "leak:libfontconfig.so*\n"
           "leak:libQt*.so*\n"
           "leak:libqoffscreen.so*\n"
           "leak:libqsvgicon.so*\n"
           ;
}
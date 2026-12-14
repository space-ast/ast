///
/// @file      guiAppInit.cpp
/// @brief     验证 aQAppInit 在无显示器的环境里也能创建真正的 QApplication
/// @details   CI 上没有显示设备，界面测试靠 QT_QPA_PLATFORM=offscreen 运行
/// @author    axel
/// @date      2026-12-13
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

#include "ast/AstGUIAPI.hpp"
#include <QApplication>
#include <QCoreApplication>
#include <QStringList>
#include <QWidget>
#include <cstdio>

AST_USING_NAMESPACE

int main(int argc, char* argv[])
{
    // 不自己构造 QApplication：交给 aQAppInit 判断
    errc_t rc = aQAppInit(argc, argv);
    if(rc != eNoError)
    {
        std::fprintf(stderr, "aQAppInit() 失败，rc=%d\n", (int)rc);
        return 1;
    }

    if(!aGuiAvailable())
    {
        std::fprintf(stderr, "aGuiAvailable() 为 false：aQAppInit 没有创建 QApplication\n");
        return 1;
    }

    auto* app = qobject_cast<QApplication*>(QCoreApplication::instance());
    if(!app)
    {
        std::fprintf(stderr, "QCoreApplication::instance() 不是 QApplication\n");
        return 1;
    }

    // 验证交给 Qt 的 argc/argv 生命周期：构造完成后 arguments() 仍要能读到原始命令行
    const QStringList args = QCoreApplication::arguments();
    if(args.isEmpty() || args.first().isEmpty())
    {
        std::fprintf(stderr, "QCoreApplication::arguments() 异常（为空或 argv[0] 为空）\n");
        return 1;
    }

    // 真正构造一次控件，确认不是"名义上可用"
    QWidget widget;
    widget.resize(120, 40);
    widget.show();
    QCoreApplication::processEvents();

    if(widget.width() <= 0 || widget.height() <= 0)
    {
        std::fprintf(stderr, "控件尺寸无效：%dx%d\n", widget.width(), widget.height());
        return 1;
    }

    std::printf("qt platform: %s, gui available: %d, argv[0]: %s, widget: %dx%d\n",
                qPrintable(app->platformName()), (int)aGuiAvailable(),
                qPrintable(args.first()), widget.width(), widget.height());
    return 0;
}

#else
#include <stdio.h>
int main(){
    puts("没有启用Qt库");
    return 0;
}
#endif

#ifdef AST_WITH_QT
#include "AstGlobal.h"
#include "ast/DragForce.hpp"
#include "ast/UiDragForce.hpp"
#include <QApplication>

AST_USING_NAMESPACE

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    
    // 创建大气阻力模型对象
    SharedPtr<DragForce> dragForce = new DragForce();
    
    // 创建界面
    UiDragForce ui(dragForce.get());
    ui.show();
    
    return app.exec();
}
#else
#include <stdio.h>
int main(){
    puts("没有启用Qt库");
    return 0;
}
#endif

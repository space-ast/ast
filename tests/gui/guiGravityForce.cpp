#ifdef AST_WITH_QT
#include "AstGlobal.h"
#include "ast/GravityForce.hpp"
#include "ast/UiGravityForce.hpp"
#include <QApplication>

AST_USING_NAMESPACE

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    
    // 创建引力模型对象
    SharedPtr<GravityForce> gravityForce = new GravityForce();
    
    // 创建界面
    UiGravityForce ui(gravityForce.get());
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

#ifdef AST_WITH_QT
#include "AstGlobal.h"
#include "ast/ThirdBodyForce.hpp"
#include "ast/UiThirdBodyForce.hpp"
#include <QApplication>

AST_USING_NAMESPACE

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    
    // 创建三体引力模型对象
    SharedPtr<ThirdBodyForce> thirdBodyForce = new ThirdBodyForce();
    
    // 创建界面
    UiThirdBodyForce ui(thirdBodyForce.get());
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

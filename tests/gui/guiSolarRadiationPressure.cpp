#ifdef AST_WITH_QT
#include "AstGlobal.h"
#include "ast/SolarRadiationPressure.hpp"
#include "ast/UiSolarRadiationPressure.hpp"
#include <QApplication>

AST_USING_NAMESPACE

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    
    // 创建太阳光压模型对象
    SharedPtr<SolarRadiationPressure> solarRadiationPressure = new SolarRadiationPressure();
    
    // 创建界面
    UiSolarRadiationPressure ui(solarRadiationPressure.get());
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

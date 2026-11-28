#include <QApplication>
#include <QCoreApplication>
#include <QDebug>
#include <QGuiApplication>
#include <QString>

#include "app/application.h"
#include "main_window.h"

/*!
    \brief 程序入口。

    这里只做三件事：
      1. 设置高 DPI 基线（必须在 QApplication 构造之前）；
      2. 创建 QApplication；
      3. 交给 Application 做应用级初始化，然后装上主窗口、进入事件循环。

    业务初始化不进 main，统一收敛到 Application，便于后续步骤加入
    日志、配置、数据库与插件管理器时不改入口。
*/
int main(int argc, char* argv[])
{
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
    // Qt 5：高 DPI 需要显式开启。PassThrough 保留分数缩放，
    // 避免 125% / 150% 缩放下控件被四舍五入成"半像素"而发虚。
    QCoreApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
    QCoreApplication::setAttribute(Qt::AA_UseHighDpiPixmaps);
    QGuiApplication::setHighDpiScaleFactorRoundingPolicy(
        Qt::HighDpiScaleFactorRoundingPolicy::PassThrough);
#endif

    QApplication app(argc, argv);

    litetools::Application application(&app);
    QString error;
    if (!application.initialize(&error)) {
        qWarning().noquote() << QStringLiteral("[LiteTools] 初始化失败：") << error;
        return 1;
    }

    litetools::MainWindow window;
    window.show();

    return application.exec();
}

#include <QApplication>
#include <QCoreApplication>
#include <QDebug>
#include <QGuiApplication>
#include <QString>

#include "app/application.h"
#include "main_window.h"

/*!
    \brief 程序入口。

    只做四件事：
      1. 设置高 DPI 基线（必须在 QApplication 构造之前）；
      2. 创建 QApplication；
      3. 交给 Application 做应用级初始化；
      4. 装配主窗口并进入事件循环。

    业务初始化不进 main，统一收敛到 Application。
*/
int main(int argc, char* argv[])
{
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
    // Qt 5：高 DPI 需要显式开启。PassThrough 保留分数缩放，
    // 避免 125% / 150% 缩放下控件被四舍五入而发虚。
    QCoreApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
    QCoreApplication::setAttribute(Qt::AA_UseHighDpiPixmaps);
    QGuiApplication::setHighDpiScaleFactorRoundingPolicy(
        Qt::HighDpiScaleFactorRoundingPolicy::PassThrough);
#endif

    QApplication app(argc, argv);

    litetools::Application application(&app);
    QString error;
    const litetools::Application::InitResult result = application.initialize(&error);

    if (result == litetools::Application::InitResult::AlreadyRunning) {
        // 已通知既有实例，本进程无需再显示窗口
        return 0;
    }
    if (result == litetools::Application::InitResult::OkExit) {
        // --list-plugins 这类"执行完即退出"的命令行模式
        return 0;
    }
    if (result == litetools::Application::InitResult::Failed) {
        qCritical().noquote() << QStringLiteral("[LiteTools] 启动失败：") << error;
        return 1;
    }

    litetools::MainWindow window(application.pages(), application.plugins(),
                                 application.theme(), application.settings(),
                                 application.paths());

    // 托盘可用时隐藏主窗口不算"关闭最后一个窗口"：后台服务（剪贴板监听）要继续跑，
    // 退出只走托盘菜单的"退出"（或用户取消"关闭时隐藏到托盘"后的关闭）。
    if (window.hasSystemTray()) {
        QApplication::setQuitOnLastWindowClosed(false);
    }

    // 插件通知 -> 主窗口 Toast（先连接，插件初始化期间发出的通知才不会丢）
    QObject::connect(&application, &litetools::Application::notificationRequested,
                     &window, [&window](const QString& title, const QString& message, int level) {
                         window.showToast(title, message, level);
                     });

    // 第二个实例被启动时，把已有窗口（可能藏在托盘里）拉到前台
    QObject::connect(&application, &litetools::Application::activationRequested,
                     &window, &litetools::MainWindow::showFromTray);

    // 插件请求跳页（例如全局快捷键唤起工具）：同时把窗口从托盘/后台带到前台，
    // 否则用户按了快捷键却看不到任何变化。
    QObject::connect(&application, &litetools::Application::navigationRequested,
                     &window, [&window](const QString& pageId) {
                         window.showFromTray();
                         window.activatePage(pageId);
                     });

    // 托盘菜单的"退出"：结束事件循环，析构时由 Application 依次停用并卸载插件
    QObject::connect(&window, &litetools::MainWindow::quitRequested,
                     &app, [&app]() { app.quit(); });

    // 主窗口就绪后再初始化/激活插件：插件在 initialize 里可能需要 hostWindow()
    application.startPlugins(&window);

    window.show();

    return application.exec();
}

#ifndef LITETOOLS_UI_MAIN_WINDOW_H
#define LITETOOLS_UI_MAIN_WINDOW_H

#include <QMainWindow>

namespace litetools {

/*!
    \brief 主窗口。

    当前为步骤 2 的占位实现：标题、尺寸、窗口图标与一段占位文案。
    步骤 9 将替换为无边框窗口 + 侧边导航 + 懒加载页面容器；
    在此之前不实现主题与交互，避免与后续设计冲突。

    \note 窗口图标从 qrc 加载；若部署环境缺少 Qt Svg 图像插件，
          图标为 null 属可接受降级，不应导致启动失败。
*/
class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget* parent = nullptr);
};

} // namespace litetools

#endif // LITETOOLS_UI_MAIN_WINDOW_H

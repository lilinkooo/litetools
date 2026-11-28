#ifndef LITETOOLS_CORE_APPLICATION_H
#define LITETOOLS_CORE_APPLICATION_H

#include <QObject>
#include <QString>

class QApplication;

namespace litetools {

/*!
    \brief 宿主启动编排。

    只处理"应用级"初始化：元信息、样式基线，以及后续步骤加入的
    日志 / 配置 / 数据库 / 插件管理器（步骤 3 起逐步接入）。

    \note 不创建主窗口。窗口属于 src/ui，由 src/app 负责装配，
          core 对 ui 零依赖，保证模块边界单向。
*/
class Application : public QObject
{
    Q_OBJECT

public:
    explicit Application(QApplication* app, QObject* parent = nullptr);

    /*!
        \brief 初始化应用级设施。

        \param errorMessage 非空时写回失败原因（可直接展示给用户）
        \return 成功返回 true；失败时调用方应退出，不要带病运行
    */
    bool initialize(QString* errorMessage = nullptr);

    //! 进入事件循环，返回进程退出码
    int exec();

private:
    QApplication* m_app = nullptr;
};

} // namespace litetools

#endif // LITETOOLS_CORE_APPLICATION_H

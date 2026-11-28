#ifndef LITETOOLS_CORE_EVENT_EVENT_BUS_H
#define LITETOOLS_CORE_EVENT_EVENT_BUS_H

#include <QObject>
#include <QString>
#include <QVector>

#include "litetools/plugin/plugin_services.h"

namespace litetools {

/*!
    \brief 插件与宿主之间、插件与插件之间的解耦通信。

    设计要点（ADR-0002 §6.1）：

      · 主题名形如 `clipboard/itemAdded`、`theme/changed`；
      · `publish()` 默认同步、在订阅方所在线程（GUI 线程）投递；
        从后台线程调用时会自动切回 EventBus 所属线程（队列连接），
        避免插件在自己的线程里直接触发 UI 回调；
      · 订阅回调抛出的异常不会穿透宿主（内部捕获并记日志）；
      · 分发前对订阅表做快照，回调里退订/新增不会破坏本轮遍历。

    \note 订阅与退订应在 GUI 线程完成（通常发生在 initialize/shutdown）。
*/
class EventBus final : public QObject, public plugin::IEventBus
{
    Q_OBJECT

public:
    explicit EventBus(QObject* parent = nullptr);

    int subscribe(const QString& topic, plugin::EventHandler handler) override;
    void unsubscribe(int subscriptionId) override;
    void publish(const QString& topic, const QVariantMap& payload) override;

    int subscriptionCount() const;

private:
    struct Subscription
    {
        int id = 0;
        QString topic;
        plugin::EventHandler handler;
    };

    QVector<Subscription> m_subscriptions;
    int m_nextId = 1;
};

} // namespace litetools

#endif // LITETOOLS_CORE_EVENT_EVENT_BUS_H

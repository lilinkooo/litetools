#include "event/event_bus.h"

#include "log/logger.h"

#include <QThread>

#include <exception>
#include <utility>

namespace litetools {
namespace {

const QString kLogCategory = QStringLiteral("lt.event");

} // namespace

EventBus::EventBus(QObject* parent)
    : QObject(parent)
{
}

int EventBus::subscribe(const QString& topic, plugin::EventHandler handler)
{
    if (topic.isEmpty() || !handler) {
        return 0;
    }

    Subscription subscription;
    subscription.id = m_nextId++;
    subscription.topic = topic;
    subscription.handler = std::move(handler);
    m_subscriptions.append(std::move(subscription));

    return m_subscriptions.last().id;
}

void EventBus::unsubscribe(int subscriptionId)
{
    for (int index = 0; index < m_subscriptions.size(); ++index) {
        if (m_subscriptions.at(index).id == subscriptionId) {
            m_subscriptions.remove(index);
            return;
        }
    }
}

void EventBus::publish(const QString& topic, const QVariantMap& payload)
{
    if (topic.isEmpty()) {
        return;
    }

    // 后台线程发布：切回事件总线所属线程再分发，避免跨线程直接碰 UI
    if (QThread::currentThread() != thread()) {
        QMetaObject::invokeMethod(this,
                                  [this, topic, payload]() { publish(topic, payload); },
                                  Qt::QueuedConnection);
        return;
    }

    // 快照：允许回调里退订或新增而不破坏本次遍历
    const QVector<Subscription> snapshot = m_subscriptions;

    for (const Subscription& subscription : snapshot) {
        if (subscription.topic != topic) {
            continue;
        }

        try {
            subscription.handler(topic, payload);
        } catch (const std::exception& exception) {
            logError(kLogCategory,
                     QStringLiteral("事件 %1 的订阅回调抛出异常：%2")
                         .arg(topic, QString::fromUtf8(exception.what())));
        } catch (...) {
            logError(kLogCategory,
                     QStringLiteral("事件 %1 的订阅回调抛出未知异常").arg(topic));
        }
    }
}

int EventBus::subscriptionCount() const
{
    return m_subscriptions.size();
}

} // namespace litetools

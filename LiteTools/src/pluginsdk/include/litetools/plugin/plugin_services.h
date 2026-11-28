#ifndef LITETOOLS_PLUGIN_PLUGIN_SERVICES_H
#define LITETOOLS_PLUGIN_PLUGIN_SERVICES_H

#include <QColor>
#include <QString>
#include <QStringList>
#include <QVariant>
#include <QVariantList>
#include <QVariantMap>

#include <functional>

namespace litetools {
namespace plugin {

// ---------------------------------------------------------------------------
// 日志
// ---------------------------------------------------------------------------

enum class PluginLogLevel {
    Trace,
    Debug,
    Info,
    Warn,
    Error
};

/*!
    \brief 插件日志接口。

    宿主实现会自动给每条日志加上插件 id 前缀，并写入与核心相同的日志文件，
    插件不需要（也不应该）自行打开日志文件。
*/
class ILogger
{
public:
    virtual ~ILogger() = default;
    virtual void log(PluginLogLevel level, const QString& message) = 0;

    void trace(const QString& message) { log(PluginLogLevel::Trace, message); }
    void debug(const QString& message) { log(PluginLogLevel::Debug, message); }
    void info(const QString& message) { log(PluginLogLevel::Info, message); }
    void warn(const QString& message) { log(PluginLogLevel::Warn, message); }
    void error(const QString& message) { log(PluginLogLevel::Error, message); }
};

// ---------------------------------------------------------------------------
// 事件总线
// ---------------------------------------------------------------------------

//! 事件主题建议形如 "clipboard/itemAdded"、"theme/changed"
using EventHandler = std::function<void(const QString& topic, const QVariantMap& payload)>;

/*!
    \brief 插件间解耦通信。

    \note publish 默认同步、在 GUI 线程投递；后台线程发布需自行切回 GUI 线程。
          订阅回调里抛出的异常不会穿透宿主（实现内部捕获并记日志），但插件仍应避免抛异常。
*/
class IEventBus
{
public:
    virtual ~IEventBus() = default;

    //! 返回订阅 id（用于退订）
    virtual int subscribe(const QString& topic, EventHandler handler) = 0;
    virtual void unsubscribe(int subscriptionId) = 0;
    virtual void publish(const QString& topic, const QVariantMap& payload) = 0;
};

// ---------------------------------------------------------------------------
// 存储
// ---------------------------------------------------------------------------

/*!
    \brief 插件私有存储。

    两层能力：

      · 键值：适合少量配置（如 "maxItems"、"enabled"），宿主自动按插件隔离；
      · SQL：需要结构化数据时，用 scopedTableName() 取得带前缀的表名后自行建表，
        所有 SQL 走宿主的唯一连接（**仅限 GUI 线程**）。

    约定：表名必须使用 scopedTableName() 的返回值，不要手写表名，
          否则插件之间可能互相同名覆盖。
*/
class IStorage
{
public:
    virtual ~IStorage() = default;

    virtual QVariant value(const QString& key, const QVariant& defaultValue = QVariant()) const = 0;
    virtual void setValue(const QString& key, const QVariant& value) = 0;
    virtual QStringList keys(const QString& prefix = QString()) const = 0;

    //! 返回 `<pluginId>_<suffix>` 形式的表名
    virtual QString scopedTableName(const QString& suffix) const = 0;

    //! 执行一条 SQL；失败时写回原因
    virtual bool execute(const QString& sql,
                         const QVariantList& binds = QVariantList(),
                         QString* errorMessage = nullptr) = 0;

    //! 查询多行；每行以列名 → 值 的映射返回
    virtual QList<QVariantMap> query(const QString& sql,
                                     const QVariantList& binds = QVariantList(),
                                     QString* errorMessage = nullptr) const = 0;
};

// ---------------------------------------------------------------------------
// 主题
// ---------------------------------------------------------------------------

/*!
    \brief 只读主题访问。

    插件不直接读 QSS 文件：颜色与尺寸一律按令牌名取，主题切换时宿主回调通知。
    令牌清单见 docs/adr/0004-ui-and-theme.md §4。
*/
class IThemeAccess
{
public:
    virtual ~IThemeAccess() = default;

    virtual bool isDark() const = 0;
    virtual QColor color(const QString& token, const QColor& fallback = QColor()) const = 0;
    virtual int metric(const QString& token, int fallback = 0) const = 0;

    //! 注册主题变更回调，返回句柄（用于退订）
    virtual int addChangeHandler(std::function<void()> handler) = 0;
    virtual void removeChangeHandler(int handlerId) = 0;
};

// ---------------------------------------------------------------------------
// 通知
// ---------------------------------------------------------------------------

enum class NotificationLevel {
    Info,
    Success,
    Warning,
    Error
};

/*!
    \brief 面向用户的轻提示（非模态）。

    宿主决定呈现方式（当前规划为主窗口 Toast），插件不要自己弹 QMessageBox。
*/
class INotifier
{
public:
    virtual ~INotifier() = default;
    virtual void notify(const QString& title,
                        const QString& message,
                        NotificationLevel level = NotificationLevel::Info) = 0;
};

} // namespace plugin
} // namespace litetools

#endif // LITETOOLS_PLUGIN_PLUGIN_SERVICES_H

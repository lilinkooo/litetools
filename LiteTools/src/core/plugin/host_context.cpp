#include "plugin/host_context.h"

#include "config/settings_store.h"
#include "db/database.h"
#include "event/event_bus.h"
#include "log/logger.h"

#include "litetools/plugin/plugin_version.h"

#include <QDateTime>
#include <QDir>
#include <QHash>
#include <QSqlError>
#include <QSqlQuery>
#include <QSqlRecord>
#include <QVariant>

#include <utility>

namespace litetools {
namespace {

// ---------------------------------------------------------------------------
// 日志：把插件日志并入宿主日志，分类统一为 lt.plugin.<id>
// ---------------------------------------------------------------------------
class PluginLogger final : public plugin::ILogger
{
public:
    explicit PluginLogger(QString pluginId)
        : m_category(QStringLiteral("lt.plugin.") + pluginId)
    {
    }

    void log(plugin::PluginLogLevel level, const QString& message) override
    {
        LogLevel mapped = LogLevel::Info;
        switch (level) {
        case plugin::PluginLogLevel::Trace: mapped = LogLevel::Trace; break;
        case plugin::PluginLogLevel::Debug: mapped = LogLevel::Debug; break;
        case plugin::PluginLogLevel::Info:  mapped = LogLevel::Info; break;
        case plugin::PluginLogLevel::Warn:  mapped = LogLevel::Warn; break;
        case plugin::PluginLogLevel::Error: mapped = LogLevel::Error; break;
        }
        logMessage(mapped, m_category, message);
    }

private:
    QString m_category;
};

// ---------------------------------------------------------------------------
// 存储：plugin_kv + 带前缀的表名 + SQL 直通；数据库不可用时退化为内存
// ---------------------------------------------------------------------------
class PluginStorage final : public plugin::IStorage
{
public:
    PluginStorage(QString pluginId, Database* database)
        : m_pluginId(std::move(pluginId))
        , m_database(database)
    {
    }

    QVariant value(const QString& key, const QVariant& defaultValue) const override
    {
        if (!available()) {
            return m_memory.value(key, defaultValue);
        }

        QSqlQuery query(m_database->connection());
        query.prepare(QStringLiteral(
            "SELECT value FROM plugin_kv WHERE plugin_id = ? AND key = ?"));
        query.addBindValue(m_pluginId);
        query.addBindValue(key);
        if (!query.exec() || !query.next()) {
            return defaultValue;
        }
        return SettingsStore::decodeValue(query.value(0).toString());
    }

    void setValue(const QString& key, const QVariant& value) override
    {
        if (!available()) {
            m_memory.insert(key, value);
            return;
        }

        QSqlQuery query(m_database->connection());
        query.prepare(QStringLiteral(
            "INSERT OR REPLACE INTO plugin_kv(plugin_id, key, value, updated_at) "
            "VALUES(?, ?, ?, ?)"));
        query.addBindValue(m_pluginId);
        query.addBindValue(key);
        query.addBindValue(SettingsStore::encodeValue(value));
        query.addBindValue(QDateTime::currentSecsSinceEpoch());
        if (!query.exec()) {
            logWarn(QStringLiteral("lt.plugin.") + m_pluginId,
                    QStringLiteral("写入插件设置失败：%1").arg(query.lastError().text()));
        }
    }

    QStringList keys(const QString& prefix) const override
    {
        QStringList result;

        if (!available()) {
            for (auto it = m_memory.constBegin(); it != m_memory.constEnd(); ++it) {
                if (prefix.isEmpty() || it.key().startsWith(prefix)) {
                    result.append(it.key());
                }
            }
            result.sort();
            return result;
        }

        QSqlQuery query(m_database->connection());
        query.prepare(QStringLiteral("SELECT key FROM plugin_kv WHERE plugin_id = ?"));
        query.addBindValue(m_pluginId);
        if (query.exec()) {
            while (query.next()) {
                const QString key = query.value(0).toString();
                if (prefix.isEmpty() || key.startsWith(prefix)) {
                    result.append(key);
                }
            }
        }
        result.sort();
        return result;
    }

    QString scopedTableName(const QString& suffix) const override
    {
        return QStringLiteral("plugin_%1_%2").arg(sanitize(m_pluginId), sanitize(suffix));
    }

    bool execute(const QString& sql,
                 const QVariantList& binds,
                 QString* errorMessage) override
    {
        if (!available()) {
            if (errorMessage != nullptr) {
                *errorMessage = QStringLiteral("数据库不可用，插件 SQL 无法执行。");
            }
            return false;
        }

        QSqlQuery query(m_database->connection());
        if (!query.prepare(sql)) {
            if (errorMessage != nullptr) {
                *errorMessage = query.lastError().text();
            }
            return false;
        }
        for (const QVariant& bind : binds) {
            query.addBindValue(bind);
        }
        if (!query.exec()) {
            if (errorMessage != nullptr) {
                *errorMessage = query.lastError().text();
            }
            return false;
        }
        return true;
    }

    QList<QVariantMap> query(const QString& sql,
                             const QVariantList& binds,
                             QString* errorMessage) const override
    {
        QList<QVariantMap> rows;
        if (!available()) {
            if (errorMessage != nullptr) {
                *errorMessage = QStringLiteral("数据库不可用，插件 SQL 无法执行。");
            }
            return rows;
        }

        QSqlQuery statement(m_database->connection());
        if (!statement.prepare(sql)) {
            if (errorMessage != nullptr) {
                *errorMessage = statement.lastError().text();
            }
            return rows;
        }
        for (const QVariant& bind : binds) {
            statement.addBindValue(bind);
        }
        if (!statement.exec()) {
            if (errorMessage != nullptr) {
                *errorMessage = statement.lastError().text();
            }
            return rows;
        }

        while (statement.next()) {
            QVariantMap row;
            const QSqlRecord record = statement.record();
            for (int index = 0; index < record.count(); ++index) {
                row.insert(record.fieldName(index), statement.value(index));
            }
            rows.append(row);
        }
        return rows;
    }

private:
    bool available() const
    {
        return (m_database != nullptr) && m_database->isOpen();
    }

    static QString sanitize(const QString& text)
    {
        QString result;
        result.reserve(text.size());
        for (const QChar character : text) {
            result.append(character.isLetterOrNumber() ? character : QLatin1Char('_'));
        }
        return result;
    }

    QString m_pluginId;
    Database* m_database = nullptr;
    QHash<QString, QVariant> m_memory; // 数据库不可用时的降级存储
};

// ---------------------------------------------------------------------------
// 主题：步骤 8 前的占位实现（返回调用方给出的默认值）
// ---------------------------------------------------------------------------
class ThemeAccessStub final : public plugin::IThemeAccess
{
public:
    bool isDark() const override { return false; }

    QColor color(const QString& token, const QColor& fallback) const override
    {
        Q_UNUSED(token)
        return fallback;
    }

    int metric(const QString& token, int fallback) const override
    {
        Q_UNUSED(token)
        return fallback;
    }

    int addChangeHandler(std::function<void()> handler) override
    {
        Q_UNUSED(handler)
        return 0;
    }

    void removeChangeHandler(int handlerId) override { Q_UNUSED(handlerId) }
};

// ---------------------------------------------------------------------------
// 通知：步骤 9 的 Toast 之前的占位实现，写入宿主日志
// ---------------------------------------------------------------------------
class NotifierStub final : public plugin::INotifier
{
public:
    explicit NotifierStub(QString pluginId)
        : m_pluginId(std::move(pluginId))
    {
    }

    void notify(const QString& title,
                const QString& message,
                plugin::NotificationLevel level) override
    {
        LogLevel mapped = LogLevel::Info;
        switch (level) {
        case plugin::NotificationLevel::Info:    mapped = LogLevel::Info; break;
        case plugin::NotificationLevel::Success: mapped = LogLevel::Info; break;
        case plugin::NotificationLevel::Warning: mapped = LogLevel::Warn; break;
        case plugin::NotificationLevel::Error:   mapped = LogLevel::Error; break;
        }
        logMessage(mapped, QStringLiteral("lt.ui"),
                   QStringLiteral("[%1] %2：%3").arg(m_pluginId, title, message));
    }

private:
    QString m_pluginId;
};

} // namespace

HostContext::HostContext(QString pluginId,
                         Database* database,
                         EventBus* eventBus,
                         const QString& dataRoot,
                         QWidget* hostWindow,
                         std::function<void(const QString&)> navigationHandler)
    : m_pluginId(std::move(pluginId))
    , m_hostWindow(hostWindow)
    , m_navigationHandler(std::move(navigationHandler))
    , m_eventBus(eventBus)
{
    m_logger = std::make_unique<PluginLogger>(m_pluginId);
    m_storage = std::make_unique<PluginStorage>(m_pluginId, database);
    m_theme = std::make_unique<ThemeAccessStub>();
    m_notifier = std::make_unique<NotifierStub>(m_pluginId);

    m_pluginDataDir = QDir(dataRoot).filePath(QStringLiteral("plugins/") + m_pluginId);
    if (!QDir().mkpath(m_pluginDataDir)) {
        m_logger->warn(QStringLiteral("无法创建插件数据目录：%1")
                           .arg(QDir::toNativeSeparators(m_pluginDataDir)));
    }
}

HostContext::~HostContext() = default;

int HostContext::hostApiVersion() const
{
    return LT_PLUGIN_API_VERSION;
}

plugin::ILogger* HostContext::logger()
{
    return m_logger.get();
}

plugin::IEventBus* HostContext::events()
{
    return m_eventBus;
}

plugin::IStorage* HostContext::storage()
{
    return m_storage.get();
}

plugin::IThemeAccess* HostContext::theme()
{
    return m_theme.get();
}

plugin::INotifier* HostContext::notifier()
{
    return m_notifier.get();
}

QString HostContext::pluginDataDir() const
{
    return m_pluginDataDir;
}

QWidget* HostContext::hostWindow()
{
    return m_hostWindow;
}

void HostContext::requestNavigation(const QString& pageId)
{
    if (m_navigationHandler) {
        m_navigationHandler(pageId);
        return;
    }
    m_logger->warn(QStringLiteral("请求导航到 %1，但宿主未提供导航处理器").arg(pageId));
}

} // namespace litetools

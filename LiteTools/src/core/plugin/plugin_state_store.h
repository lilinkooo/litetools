#ifndef LITETOOLS_CORE_PLUGIN_PLUGIN_STATE_STORE_H
#define LITETOOLS_CORE_PLUGIN_PLUGIN_STATE_STORE_H

#include <QHash>
#include <QString>

namespace litetools {

class Database;

/*!
    \brief 插件启用状态与最近错误的持久化（`plugin_state` 表）。

    设计要点：

      · 表在迁移 v1 中已建好；本类只读写，不做迁移；
      · 内存中保留一份状态缓存，数据库不可用时自动退化为"仅本次运行有效"，
        与 SettingsStore 的降级策略保持一致；
      · 版本号与启用状态一起维护：插件升级后仍保持用户选择的启用/禁用。
*/
class PluginStateStore
{
public:
    explicit PluginStateStore(Database* database);

    //! 未记录过的插件默认启用
    bool isEnabled(const QString& pluginId, bool defaultValue = true) const;

    //! 写入启用状态；version 非空时同时更新记录的版本
    void setEnabled(const QString& pluginId, bool enabled, const QString& version = QString());

    void setLastError(const QString& pluginId, const QString& error);
    QString lastError(const QString& pluginId) const;

    bool isPersistent() const;

private:
    struct State
    {
        bool enabled = true;
        QString version;
        QString lastError;
    };

    void load();

    Database* m_database = nullptr;
    QHash<QString, State> m_states;
};

} // namespace litetools

#endif // LITETOOLS_CORE_PLUGIN_PLUGIN_STATE_STORE_H

#ifndef LITETOOLS_CORE_CONFIG_SETTINGS_STORE_H
#define LITETOOLS_CORE_CONFIG_SETTINGS_STORE_H

#include <QHash>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariant>

namespace litetools {

class Database;

/*!
    \brief 应用设置的统一读写入口（SQLite 持久化 + 内存缓存）。

    行为约定（ADR-0003 §1.4）：

      · 读取命中内存缓存，写入同时落库（写穿透）；
      · 数据库不可用时自动退化为"仅内存"模式：本次运行照常工作，重启丢失，
        由 Application 打日志提示（isPersistent() 可用于界面提示）；
      · 值的类型通过前缀编码保存，读取时还原为原本的 QVariant 类型。

    \note 分类约定：键名形如 `<domain>/<name>`，例如 `appearance/theme`、
          `window/geometry`、`plugins/allowUnloadOnLinux`。
*/
class SettingsStore : public QObject
{
    Q_OBJECT

public:
    /*!
        \param database 可为 nullptr（降级到内存模式）
    */
    explicit SettingsStore(Database* database, QObject* parent = nullptr);

    QVariant value(const QString& key, const QVariant& defaultValue = QVariant()) const;
    void setValue(const QString& key, const QVariant& value);
    bool contains(const QString& key) const;

    //! 返回匹配前缀的全部键；prefix 为空表示全部
    QStringList keys(const QString& prefix = QString()) const;

    //! 是否有持久化后端（false 表示仅内存，重启丢失）
    bool isPersistent() const;

    //! 从数据库重新加载缓存（外部修改库后调用）
    void reload();

    /*!
        \brief 清空全部设置（`--reset-config`）。

        无数据库时只清内存。成功后会发出一次 valueChanged(空字符串)，
        表示"全部变化"，订阅方应重新读取自己关心的键。
    */
    bool resetAll();

    /*!
        \brief 值编码工具（公开给插件存储复用）。

        格式为 `<类型前缀>:<载荷>`，用于在 SQLite 中保住 QVariant 的具体类型。
    */
    static QString encodeValue(const QVariant& value);
    static QVariant decodeValue(const QString& text);

signals:
    //! 单个键变化；key 为空表示整体重置
    void valueChanged(const QString& key);

private:
    bool writeToDatabase(const QString& key, const QVariant& value);

    Database* m_database = nullptr;
    QHash<QString, QVariant> m_values;
};

} // namespace litetools

#endif // LITETOOLS_CORE_CONFIG_SETTINGS_STORE_H

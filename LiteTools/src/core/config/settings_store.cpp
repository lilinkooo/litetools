#include "config/settings_store.h"

#include "db/database.h"
#include "log/logger.h"

#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonValue>
#include <QSqlError>
#include <QSqlQuery>

namespace litetools {
namespace {

const QString kLogCategory = QStringLiteral("lt.db");

} // namespace

SettingsStore::SettingsStore(Database* database, QObject* parent)
    : QObject(parent)
    , m_database(database)
{
    reload();
}

QVariant SettingsStore::value(const QString& key, const QVariant& defaultValue) const
{
    const auto it = m_values.constFind(key);
    return (it == m_values.constEnd()) ? defaultValue : it.value();
}

void SettingsStore::setValue(const QString& key, const QVariant& value)
{
    if (key.isEmpty()) {
        return;
    }
    if (m_values.contains(key) && m_values.value(key) == value) {
        return;
    }

    m_values.insert(key, value);
    writeToDatabase(key, value);
    emit valueChanged(key);
}

bool SettingsStore::contains(const QString& key) const
{
    return m_values.contains(key);
}

QStringList SettingsStore::keys(const QString& prefix) const
{
    QStringList result;
    result.reserve(m_values.size());
    for (auto it = m_values.constBegin(); it != m_values.constEnd(); ++it) {
        if (prefix.isEmpty() || it.key().startsWith(prefix)) {
            result.append(it.key());
        }
    }
    result.sort();
    return result;
}

bool SettingsStore::isPersistent() const
{
    return (m_database != nullptr) && m_database->isOpen();
}

void SettingsStore::reload()
{
    m_values.clear();
    if (!isPersistent()) {
        return;
    }

    QSqlQuery query = m_database->newQuery();
    if (!query.exec(QStringLiteral("SELECT key, value FROM settings"))) {
        logError(kLogCategory, QStringLiteral("读取设置失败：%1").arg(query.lastError().text()));
        return;
    }

    while (query.next()) {
        m_values.insert(query.value(0).toString(), decodeValue(query.value(1).toString()));
    }
}

bool SettingsStore::resetAll()
{
    m_values.clear();

    if (isPersistent()) {
        QString error;
        if (!m_database->exec(QStringLiteral("DELETE FROM settings"), &error)) {
            logError(kLogCategory, QStringLiteral("清空设置失败：%1").arg(error));
            return false;
        }
    }

    emit valueChanged(QString());
    return true;
}

bool SettingsStore::writeToDatabase(const QString& key, const QVariant& value)
{
    if (!isPersistent()) {
        return false;
    }

    QSqlQuery query = m_database->newQuery();
    query.prepare(QStringLiteral(
        "INSERT OR REPLACE INTO settings(key, value, updated_at) VALUES(?, ?, ?)"));
    query.addBindValue(key);
    query.addBindValue(encodeValue(value));
    query.addBindValue(QDateTime::currentSecsSinceEpoch());

    if (!query.exec()) {
        logWarn(kLogCategory,
                QStringLiteral("写入设置 %1 失败：%2").arg(key, query.lastError().text()));
        return false;
    }
    return true;
}

/*!
    值的编码格式：`<类型前缀>:<载荷>`。

    用前缀而不是纯 JSON，是为了保住 QVariant 的具体类型 —— JSON 只有 double，
    int 读回来会变成 double，几何尺寸、枚举这类值会被悄悄改类型。
*/
QString SettingsStore::encodeValue(const QVariant& value)
{
    switch (value.type()) {
    case QVariant::Invalid:
        return QStringLiteral("v:");
    case QVariant::Bool:
        return QStringLiteral("b:") + (value.toBool() ? QStringLiteral("1") : QStringLiteral("0"));
    case QVariant::Int:
    case QVariant::UInt:
    case QVariant::LongLong:
    case QVariant::ULongLong:
        return QStringLiteral("n:") + QString::number(value.toLongLong());
    case QVariant::Double:
        return QStringLiteral("d:") + QString::number(value.toDouble(), 'g', 17);
    case QVariant::String:
        return QStringLiteral("s:") + value.toString();
    case QVariant::StringList: {
        QJsonArray array;
        const QStringList list = value.toStringList();
        for (const QString& item : list) {
            array.append(item);
        }
        return QStringLiteral("l:")
               + QString::fromUtf8(QJsonDocument(array).toJson(QJsonDocument::Compact));
    }
    case QVariant::ByteArray:
        return QStringLiteral("x:") + QString::fromLatin1(value.toByteArray().toBase64());
    default:
        break;
    }

    const QJsonDocument document = QJsonDocument::fromVariant(value);
    if (document.isNull()) {
        return QStringLiteral("s:") + value.toString();
    }
    return QStringLiteral("j:")
           + QString::fromUtf8(document.toJson(QJsonDocument::Compact));
}

QVariant SettingsStore::decodeValue(const QString& text)
{
    if (text.size() < 2 || text.at(1) != QLatin1Char(':')) {
        return text; // 兼容手写/外部导入的裸值
    }

    const QChar kind = text.at(0);
    const QString payload = text.mid(2);

    switch (kind.unicode()) {
    case 'v':
        return QVariant();
    case 'b':
        return payload == QLatin1String("1");
    case 'n':
        return payload.toLongLong();
    case 'd':
        return payload.toDouble();
    case 's':
        return payload;
    case 'l': {
        const QJsonArray array = QJsonDocument::fromJson(payload.toUtf8()).array();
        QStringList list;
        list.reserve(array.size());
        for (const QJsonValue& item : array) {
            list.append(item.toString());
        }
        return list;
    }
    case 'x':
        return QByteArray::fromBase64(payload.toLatin1());
    case 'j': {
        const QJsonDocument document = QJsonDocument::fromJson(payload.toUtf8());
        return document.toVariant();
    }
    default:
        return text;
    }
}

} // namespace litetools

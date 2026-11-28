#ifndef LITETOOLS_FILESEARCH_FORMAT_H
#define LITETOOLS_FILESEARCH_FORMAT_H

#include <QDateTime>
#include <QLocale>
#include <QString>

namespace filesearch_format {

//! 字节数的可读形式（1.2 MB / 856 KB / 320 B）
inline QString sizeText(qint64 bytes)
{
    if (bytes < 0) {
        return QStringLiteral("—");
    }
    if (bytes < 1024) {
        return QStringLiteral("%1 B").arg(bytes);
    }

    static const char* units[] = { "KB", "MB", "GB", "TB" };
    double value = static_cast<double>(bytes) / 1024.0;
    int unit = 0;
    while (value >= 1024.0 && unit < 3) {
        value /= 1024.0;
        ++unit;
    }

    const int decimals = (value < 10.0) ? 1 : 0;
    return QStringLiteral("%1 %2")
        .arg(QString::number(value, 'f', decimals),
             QString::fromLatin1(units[unit]));
}

//! 秒级时间戳 -> "yyyy-MM-dd HH:mm"；0 显示为占位符
inline QString timeText(qint64 secondsSinceEpoch)
{
    if (secondsSinceEpoch <= 0) {
        return QStringLiteral("—");
    }
    return QDateTime::fromSecsSinceEpoch(secondsSinceEpoch)
        .toString(QStringLiteral("yyyy-MM-dd HH:mm"));
}

//! 类型列：文件夹 / "PNG 文件" / 文件
inline QString typeText(const QString& suffix, bool isDir)
{
    if (isDir) {
        return QStringLiteral("文件夹");
    }
    if (suffix.isEmpty()) {
        return QStringLiteral("文件");
    }
    return QStringLiteral("%1 文件").arg(suffix.toUpper());
}

//! 带千分位的数字（扫描/命中计数用）
inline QString countText(int value)
{
    return QLocale().toString(value);
}

} // namespace filesearch_format

#endif // LITETOOLS_FILESEARCH_FORMAT_H

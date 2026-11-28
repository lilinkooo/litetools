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

/*!
    \brief 扫描速率文本（项/秒）。

    无索引遍历的耗时几乎全在磁盘枚举上，速率是判断"为什么慢"的最直接指标：
    机械盘常见 2k–10k 项/秒，SSD 常见 30k–150k 项/秒，
    同目录重复搜索会被系统缓存抬高——所以它只用于观测趋势，不是性能承诺。
*/
inline QString rateText(int scanned, qint64 elapsedMs)
{
    if (elapsedMs <= 0 || scanned <= 0) {
        return QStringLiteral("—");
    }

    const double perSecond =
        static_cast<double>(scanned) * 1000.0 / static_cast<double>(elapsedMs);
    if (perSecond < 1.0) {
        return QStringLiteral("<1 项/秒");
    }
    return QStringLiteral("%1 项/秒")
        .arg(QLocale().toString(static_cast<qlonglong>(perSecond)));
}

} // namespace filesearch_format

#endif // LITETOOLS_FILESEARCH_FORMAT_H

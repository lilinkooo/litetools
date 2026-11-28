#ifndef LITETOOLS_CLIPBOARD_TEXT_H
#define LITETOOLS_CLIPBOARD_TEXT_H

#include <QDateTime>
#include <QString>

namespace clipboard_text {

//! 把多行文本压成单行预览；超出长度时截断并加省略号
inline QString preview(const QString& text, int maxChars = 120)
{
    QString value = text;
    value.replace(QLatin1Char('\n'), QLatin1Char(' '));
    value.replace(QLatin1Char('\r'), QLatin1Char(' '));
    value.replace(QLatin1Char('\t'), QLatin1Char(' '));
    value = value.simplified();

    if (maxChars > 0 && value.size() > maxChars) {
        value = value.left(maxChars) + QStringLiteral("…");
    }
    return value;
}

//! 历史页/面板共用的时间显示
inline QString timeLabel(qint64 secondsSinceEpoch)
{
    return QDateTime::fromSecsSinceEpoch(secondsSinceEpoch)
        .toString(QStringLiteral("MM-dd HH:mm"));
}

} // namespace clipboard_text

#endif // LITETOOLS_CLIPBOARD_TEXT_H

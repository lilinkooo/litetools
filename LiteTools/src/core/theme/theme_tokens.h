#ifndef LITETOOLS_CORE_THEME_THEME_TOKENS_H
#define LITETOOLS_CORE_THEME_THEME_TOKENS_H

#include <QColor>
#include <QHash>
#include <QString>

namespace litetools {

/*!
    \brief 一套主题的设计令牌（颜色 + 尺寸）。

    令牌是主题体系的唯一真来源：

      · QSS 模板通过 `@token` 占位符取值（ThemeManager 负责替换）；
      · 自绘控件通过 ThemeManager::color()/metric() 取值；
      · 插件通过 IThemeAccess（实现同样转发到这里）取值。

    尺寸类令牌的值带单位（如 `8px`），metric() 会去掉单位返回整数。
*/
class ThemeTokens
{
public:
    static ThemeTokens light();
    static ThemeTokens dark();

    bool contains(const QString& token) const;
    QString value(const QString& token) const;
    QColor color(const QString& token, const QColor& fallback = QColor()) const;
    int metric(const QString& token, int fallback = 0) const;

    QHash<QString, QString> all() const { return m_values; }

private:
    void set(const QString& token, const QString& value);
    void setMetrics();

    QHash<QString, QString> m_values;
};

} // namespace litetools

#endif // LITETOOLS_CORE_THEME_THEME_TOKENS_H

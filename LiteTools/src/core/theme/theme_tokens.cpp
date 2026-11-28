#include "theme/theme_tokens.h"

namespace litetools {

void ThemeTokens::set(const QString& token, const QString& value)
{
    m_values.insert(token, value);
}

void ThemeTokens::setMetrics()
{
    set(QStringLiteral("radius-sm"), QStringLiteral("4px"));
    set(QStringLiteral("radius-md"), QStringLiteral("8px"));
    set(QStringLiteral("radius-lg"), QStringLiteral("12px"));

    set(QStringLiteral("space-1"), QStringLiteral("4px"));
    set(QStringLiteral("space-2"), QStringLiteral("8px"));
    set(QStringLiteral("space-3"), QStringLiteral("12px"));
    set(QStringLiteral("space-4"), QStringLiteral("16px"));
    set(QStringLiteral("space-5"), QStringLiteral("20px"));
    set(QStringLiteral("space-6"), QStringLiteral("24px"));
    set(QStringLiteral("space-7"), QStringLiteral("28px"));
    set(QStringLiteral("space-8"), QStringLiteral("32px"));

    set(QStringLiteral("font-xs"), QStringLiteral("11px"));
    set(QStringLiteral("font-sm"), QStringLiteral("12px"));
    set(QStringLiteral("font-md"), QStringLiteral("13px"));
    set(QStringLiteral("font-lg"), QStringLiteral("16px"));
    set(QStringLiteral("font-xl"), QStringLiteral("20px"));
    set(QStringLiteral("font-2xl"), QStringLiteral("24px"));
}

ThemeTokens ThemeTokens::light()
{
    ThemeTokens tokens;

    tokens.set(QStringLiteral("bg-canvas"), QStringLiteral("#F5F6F8"));
    tokens.set(QStringLiteral("bg-surface"), QStringLiteral("#FFFFFF"));
    tokens.set(QStringLiteral("bg-elevated"), QStringLiteral("#FFFFFF"));
    tokens.set(QStringLiteral("bg-hover"), QStringLiteral("#ECEEF2"));
    tokens.set(QStringLiteral("bg-pressed"), QStringLiteral("#E2E5EA"));
    tokens.set(QStringLiteral("bg-selected"), QStringLiteral("#E8F0FE"));

    tokens.set(QStringLiteral("text-primary"), QStringLiteral("#1B1F24"));
    tokens.set(QStringLiteral("text-secondary"), QStringLiteral("#4A5560"));
    tokens.set(QStringLiteral("text-muted"), QStringLiteral("#79828C"));
    tokens.set(QStringLiteral("text-disabled"), QStringLiteral("#AEB6BF"));
    tokens.set(QStringLiteral("text-inverse"), QStringLiteral("#FFFFFF"));

    tokens.set(QStringLiteral("border-subtle"), QStringLiteral("#E3E6EA"));
    tokens.set(QStringLiteral("border-default"), QStringLiteral("#D2D7DD"));
    tokens.set(QStringLiteral("border-strong"), QStringLiteral("#B4BCC5"));
    tokens.set(QStringLiteral("border-focus"), QStringLiteral("#2F6FEB"));

    tokens.set(QStringLiteral("accent"), QStringLiteral("#2F6FEB"));
    tokens.set(QStringLiteral("accent-hover"), QStringLiteral("#2A63D2"));
    tokens.set(QStringLiteral("accent-pressed"), QStringLiteral("#2455B5"));
    tokens.set(QStringLiteral("accent-subtle"), QStringLiteral("#E8F0FE"));

    tokens.set(QStringLiteral("success"), QStringLiteral("#1F9D55"));
    tokens.set(QStringLiteral("warning"), QStringLiteral("#B7791F"));
    tokens.set(QStringLiteral("danger"), QStringLiteral("#D64545"));
    tokens.set(QStringLiteral("info"), QStringLiteral("#2F6FEB"));

    tokens.setMetrics();
    return tokens;
}

ThemeTokens ThemeTokens::dark()
{
    ThemeTokens tokens;

    tokens.set(QStringLiteral("bg-canvas"), QStringLiteral("#0F1318"));
    tokens.set(QStringLiteral("bg-surface"), QStringLiteral("#161B22"));
    tokens.set(QStringLiteral("bg-elevated"), QStringLiteral("#1C232B"));
    tokens.set(QStringLiteral("bg-hover"), QStringLiteral("#222A33"));
    tokens.set(QStringLiteral("bg-pressed"), QStringLiteral("#2A333D"));
    tokens.set(QStringLiteral("bg-selected"), QStringLiteral("#1F2F45"));

    tokens.set(QStringLiteral("text-primary"), QStringLiteral("#E6EDF3"));
    tokens.set(QStringLiteral("text-secondary"), QStringLiteral("#A8B3BF"));
    tokens.set(QStringLiteral("text-muted"), QStringLiteral("#7C8794"));
    tokens.set(QStringLiteral("text-disabled"), QStringLiteral("#5A646E"));
    tokens.set(QStringLiteral("text-inverse"), QStringLiteral("#0F1318"));

    tokens.set(QStringLiteral("border-subtle"), QStringLiteral("#232B34"));
    tokens.set(QStringLiteral("border-default"), QStringLiteral("#2E3843"));
    tokens.set(QStringLiteral("border-strong"), QStringLiteral("#3D4956"));
    tokens.set(QStringLiteral("border-focus"), QStringLiteral("#4C8DFF"));

    tokens.set(QStringLiteral("accent"), QStringLiteral("#4C8DFF"));
    tokens.set(QStringLiteral("accent-hover"), QStringLiteral("#6AA0FF"));
    tokens.set(QStringLiteral("accent-pressed"), QStringLiteral("#3B78E0"));
    tokens.set(QStringLiteral("accent-subtle"), QStringLiteral("#1B2A3D"));

    tokens.set(QStringLiteral("success"), QStringLiteral("#3FB950"));
    tokens.set(QStringLiteral("warning"), QStringLiteral("#D29922"));
    tokens.set(QStringLiteral("danger"), QStringLiteral("#F85149"));
    tokens.set(QStringLiteral("info"), QStringLiteral("#4C8DFF"));

    tokens.setMetrics();
    return tokens;
}

bool ThemeTokens::contains(const QString& token) const
{
    return m_values.contains(token);
}

QString ThemeTokens::value(const QString& token) const
{
    return m_values.value(token);
}

QColor ThemeTokens::color(const QString& token, const QColor& fallback) const
{
    const auto it = m_values.constFind(token);
    if (it == m_values.constEnd()) {
        return fallback;
    }
    const QColor parsed(it.value());
    return parsed.isValid() ? parsed : fallback;
}

int ThemeTokens::metric(const QString& token, int fallback) const
{
    QString text = m_values.value(token);
    if (text.endsWith(QStringLiteral("px"), Qt::CaseInsensitive)) {
        text.chop(2);
    }
    bool ok = false;
    const int value = text.toInt(&ok);
    return ok ? value : fallback;
}

} // namespace litetools

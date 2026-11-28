#include "theme/theme_manager.h"

#include "config/settings_store.h"
#include "log/logger.h"

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QPalette>
#include <QProcess>
#include <QSettings>
#include <QTimer>

namespace litetools {
namespace {

const QString kLogCategory = QStringLiteral("lt.theme");
const QString kThemeSheetPath = QStringLiteral(":/themes/theme.qss.in");

#ifdef Q_OS_WIN
constexpr int kWatchIntervalMs = 5000;
#elif defined(Q_OS_LINUX)
constexpr int kWatchIntervalMs = 30000;
#else
constexpr int kWatchIntervalMs = 0;
#endif

/*!
    把 `@token` 替换为令牌值。

    刻意不用正则：这里只需要处理 ASCII 字母/数字/连字符/下划线，
    手写扫描更快，也避免把 QSS 里其它 `@` 语义误伤。
*/
QString applyTokens(const QString& text, const ThemeTokens& tokens, QStringList* missingTokens)
{
    QString result;
    result.reserve(text.size() + text.size() / 4);

    int index = 0;
    while (index < text.size()) {
        const QChar character = text.at(index);

        if (character == QLatin1Char('@') && (index + 1) < text.size()) {
            int end = index + 1;
            while (end < text.size()) {
                const QChar candidate = text.at(end);
                if (candidate.isLetterOrNumber()
                    || candidate == QLatin1Char('-')
                    || candidate == QLatin1Char('_')) {
                    ++end;
                } else {
                    break;
                }
            }

            if (end > (index + 1)) {
                const QString token = text.mid(index + 1, end - index - 1);
                if (tokens.contains(token)) {
                    result.append(tokens.value(token));
                    index = end;
                    continue;
                }
                if (missingTokens != nullptr && !missingTokens->contains(token)) {
                    missingTokens->append(token);
                }
            }
        }

        result.append(character);
        ++index;
    }

    return result;
}

} // namespace

ThemeManager::ThemeManager(SettingsStore* settings, QObject* parent)
    : QObject(parent)
    , m_settings(settings)
{
    if (m_settings != nullptr) {
        const QString stored = m_settings->value(
            QStringLiteral("appearance/theme"), QStringLiteral("system")).toString();

        ThemeMode storedMode = ThemeMode::System;
        if (parseMode(stored, &storedMode)) {
            m_mode = storedMode;
        }
    }

    m_watcher = new QTimer(this);
    m_watcher->setTimerType(Qt::CoarseTimer);
    connect(m_watcher, &QTimer::timeout, this, &ThemeManager::onWatcherTimeout);
}

ThemeManager::~ThemeManager() = default;

void ThemeManager::applyInitialTheme()
{
    apply();
}

void ThemeManager::setMode(ThemeMode mode, bool persist)
{
    m_mode = mode;

    if (persist && m_settings != nullptr) {
        m_settings->setValue(QStringLiteral("appearance/theme"), modeName(mode));
    }

    apply();
}

void ThemeManager::apply()
{
    m_dark = (m_mode == ThemeMode::Dark)
             || (m_mode == ThemeMode::System && systemPrefersDark());

    m_tokens = m_dark ? ThemeTokens::dark() : ThemeTokens::light();

    QApplication* application = qApp;
    if (application != nullptr) {
        // QPalette：QSS 覆盖不到的原生控件（对话框、菜单、ToolTip）靠它
        QPalette palette = application->palette();
        palette.setColor(QPalette::Window, m_tokens.color(QStringLiteral("bg-canvas")));
        palette.setColor(QPalette::WindowText, m_tokens.color(QStringLiteral("text-primary")));
        palette.setColor(QPalette::Base, m_tokens.color(QStringLiteral("bg-surface")));
        palette.setColor(QPalette::AlternateBase, m_tokens.color(QStringLiteral("bg-elevated")));
        palette.setColor(QPalette::Text, m_tokens.color(QStringLiteral("text-primary")));
        palette.setColor(QPalette::Button, m_tokens.color(QStringLiteral("bg-surface")));
        palette.setColor(QPalette::ButtonText, m_tokens.color(QStringLiteral("text-primary")));
        palette.setColor(QPalette::BrightText, m_tokens.color(QStringLiteral("danger")));
        palette.setColor(QPalette::Highlight, m_tokens.color(QStringLiteral("accent")));
        palette.setColor(QPalette::HighlightedText, m_tokens.color(QStringLiteral("text-inverse")));
        palette.setColor(QPalette::ToolTipBase, m_tokens.color(QStringLiteral("bg-elevated")));
        palette.setColor(QPalette::ToolTipText, m_tokens.color(QStringLiteral("text-primary")));
        palette.setColor(QPalette::PlaceholderText, m_tokens.color(QStringLiteral("text-muted")));
        palette.setColor(QPalette::Link, m_tokens.color(QStringLiteral("accent")));

        palette.setColor(QPalette::Disabled, QPalette::Text,
                         m_tokens.color(QStringLiteral("text-disabled")));
        palette.setColor(QPalette::Disabled, QPalette::WindowText,
                         m_tokens.color(QStringLiteral("text-disabled")));
        palette.setColor(QPalette::Disabled, QPalette::ButtonText,
                         m_tokens.color(QStringLiteral("text-disabled")));

        application->setPalette(palette);

        QFile sheetFile(kThemeSheetPath);
        if (!sheetFile.open(QIODevice::ReadOnly)) {
            logError(kLogCategory,
                     QStringLiteral("无法读取主题模板：%1").arg(kThemeSheetPath));
        } else {
            QStringList missingTokens;
            const QString sheet = applyTokens(
                QString::fromUtf8(sheetFile.readAll()), m_tokens, &missingTokens);
            application->setStyleSheet(sheet);

            if (!missingTokens.isEmpty()) {
                logWarn(kLogCategory,
                        QStringLiteral("主题模板引用了未定义的令牌：%1")
                            .arg(missingTokens.join(QStringLiteral(", "))));
            }
        }
    }

    updateWatcher();

    logInfo(kLogCategory,
            QStringLiteral("主题已应用：%1（模式：%2）")
                .arg(m_dark ? QStringLiteral("深色") : QStringLiteral("浅色"),
                     modeName(m_mode)));

    emit themeChanged();
}

QColor ThemeManager::color(const QString& token, const QColor& fallback) const
{
    return m_tokens.color(token, fallback);
}

int ThemeManager::metric(const QString& token, int fallback) const
{
    return m_tokens.metric(token, fallback);
}

QString ThemeManager::modeName(ThemeMode mode)
{
    switch (mode) {
    case ThemeMode::System: return QStringLiteral("system");
    case ThemeMode::Light:  return QStringLiteral("light");
    case ThemeMode::Dark:   return QStringLiteral("dark");
    }
    return QStringLiteral("system");
}

bool ThemeManager::parseMode(const QString& name, ThemeMode* mode)
{
    if (mode == nullptr) {
        return false;
    }

    const QString normalized = name.trimmed().toLower();
    if (normalized == QLatin1String("system")) {
        *mode = ThemeMode::System;
        return true;
    }
    if (normalized == QLatin1String("light")) {
        *mode = ThemeMode::Light;
        return true;
    }
    if (normalized == QLatin1String("dark")) {
        *mode = ThemeMode::Dark;
        return true;
    }
    return false;
}

bool ThemeManager::systemPrefersDark() const
{
#ifdef Q_OS_WIN
    // Windows 10/11：AppsUseLightTheme = 0 表示深色
    QSettings personalize(
        QStringLiteral("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize"),
        QSettings::NativeFormat);
    if (personalize.contains(QStringLiteral("AppsUseLightTheme"))) {
        return personalize.value(QStringLiteral("AppsUseLightTheme")).toInt() == 0;
    }
    return false;
#elif defined(Q_OS_LINUX)
    // 1) GNOME / 支持 color-scheme 的桌面
    QProcess gsettings;
    gsettings.start(QStringLiteral("gsettings"),
                    {QStringLiteral("get"),
                     QStringLiteral("org.gnome.desktop.interface"),
                     QStringLiteral("color-scheme")});
    if (gsettings.waitForFinished(300)) {
        const QString output = QString::fromUtf8(gsettings.readAllStandardOutput()).toLower();
        if (output.contains(QStringLiteral("dark"))) {
            return true;
        }
    }

    // 2) KDE：ColorScheme 名字里通常带 Dark
    QSettings kde(QDir::homePath() + QStringLiteral("/.config/kdeglobals"),
                  QSettings::IniFormat);
    const QString colorScheme = kde.value(QStringLiteral("General/ColorScheme")).toString();
    if (colorScheme.contains(QStringLiteral("dark"), Qt::CaseInsensitive)) {
        return true;
    }

    // 3) GTK 主题名
    QSettings gtk(QDir::homePath() + QStringLiteral("/.config/gtk-3.0/settings.ini"),
                  QSettings::IniFormat);
    const QString gtkTheme = gtk.value(QStringLiteral("Settings/gtk-theme-name")).toString();
    if (gtkTheme.contains(QStringLiteral("dark"), Qt::CaseInsensitive)) {
        return true;
    }

    return false;
#else
    return false;
#endif
}

void ThemeManager::updateWatcher()
{
    if (m_watcher == nullptr) {
        return;
    }

    if (m_mode == ThemeMode::System && kWatchIntervalMs > 0) {
        m_watcher->start(kWatchIntervalMs);
    } else {
        m_watcher->stop();
    }
}

void ThemeManager::onWatcherTimeout()
{
    if (m_mode != ThemeMode::System) {
        return;
    }

    const bool prefersDark = systemPrefersDark();
    if (prefersDark == m_dark) {
        return;
    }

    logInfo(kLogCategory, QStringLiteral("检测到系统主题变化，重新应用。"));
    apply();
}

} // namespace litetools

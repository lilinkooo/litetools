#ifndef LITETOOLS_CORE_THEME_THEME_MANAGER_H
#define LITETOOLS_CORE_THEME_THEME_MANAGER_H

#include <QColor>
#include <QObject>
#include <QString>

#include "theme/theme_tokens.h"

class QTimer;

namespace litetools {

class SettingsStore;

enum class ThemeMode {
    System, //!< 跟随系统（默认）
    Light,
    Dark
};

/*!
    \brief 主题的唯一管理入口。

    应用主题 = 令牌替换后的全局 QSS + 同步的 QPalette：

      · QSS 管能声明的部分（边框、圆角、内边距、字体、背景）；
      · QPalette 管 QSS 覆盖不到的原生控件（对话框、菜单、ToolTip 等）；
      · 自绘控件与插件通过 ThemeTokens / IThemeAccess 取值。

    主题模式持久化在 `settings` 表的 `appearance/theme`（system/light/dark）。
    System 模式下会以轮询方式感知系统主题变化（Windows 读注册表，
    Linux 读 gsettings / kdeglobals），轮询间隔按平台区分。
*/
class ThemeManager : public QObject
{
    Q_OBJECT

public:
    explicit ThemeManager(SettingsStore* settings, QObject* parent = nullptr);
    ~ThemeManager() override;

    //! 按当前模式应用一次（启动时调用）
    void applyInitialTheme();

    /*!
        \brief 切换主题。
        \param persist 是否写入设置（命令行设置默认持久化，便于配置默认主题）
    */
    void setMode(ThemeMode mode, bool persist = true);

    ThemeMode mode() const { return m_mode; }
    bool isDark() const { return m_dark; }

    const ThemeTokens& tokens() const { return m_tokens; }
    QColor color(const QString& token, const QColor& fallback = QColor()) const;
    int metric(const QString& token, int fallback = 0) const;

    static QString modeName(ThemeMode mode);
    static bool parseMode(const QString& name, ThemeMode* mode);

signals:
    void themeChanged();

private:
    void apply();
    bool systemPrefersDark() const;
    void updateWatcher();
    void onWatcherTimeout();

    SettingsStore* m_settings = nullptr;
    ThemeMode m_mode = ThemeMode::System;
    ThemeTokens m_tokens;
    bool m_dark = false;
    QTimer* m_watcher = nullptr;
};

} // namespace litetools

#endif // LITETOOLS_CORE_THEME_THEME_MANAGER_H

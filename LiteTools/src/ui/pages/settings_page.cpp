#include "pages/settings_page.h"

#include "config/settings_store.h"
#include "paths/app_paths.h"
#include "plugin/plugin_manager.h"
#include "theme/theme_manager.h"
#include "version.h"

#include "litetools/plugin/ISettingsPageProvider.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDesktopServices>
#include <QDir>
#include <QFileInfo>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QUrl>
#include <QVBoxLayout>

namespace litetools {
namespace {

const QString kThemeKey = QStringLiteral("appearance/theme");
const QString kCloseToTrayKey = QStringLiteral("window/closeToTray");
const QString kMinimizeToTrayKey = QStringLiteral("window/minimizeToTray");
const QString kAllowUnloadKey = QStringLiteral("plugins/allowUnloadOnLinux");

QLabel* makeSectionTitle(const QString& text, QWidget* parent)
{
    auto* label = new QLabel(text, parent);
    label->setObjectName(QStringLiteral("sectionHeader"));
    return label;
}

QLabel* makeDescription(const QString& text, QWidget* parent)
{
    auto* label = new QLabel(text, parent);
    label->setObjectName(QStringLiteral("mutedLabel"));
    label->setWordWrap(true);
    return label;
}

} // namespace

SettingsPage::SettingsPage(SettingsStore* settings,
                           ThemeManager* theme,
                           PluginManager* plugins,
                           const AppPaths* paths,
                           QWidget* parent)
    : QWidget(parent)
    , m_settings(settings)
    , m_theme(theme)
    , m_plugins(plugins)
    , m_paths(paths)
{
    setObjectName(QStringLiteral("settingsPage"));

    auto* rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(24, 20, 24, 20);
    rootLayout->setSpacing(12);

    auto* headerRow = new QHBoxLayout();
    headerRow->setSpacing(12);

    auto* title = makeSectionTitle(QStringLiteral("设置"), this);
    headerRow->addWidget(title);
    headerRow->addStretch(1);
    rootLayout->addLayout(headerRow);

    auto* scrollArea = new QScrollArea(this);
    scrollArea->setObjectName(QStringLiteral("settingsScroll"));
    scrollArea->setFrameShape(QFrame::NoFrame);
    scrollArea->setWidgetResizable(true);
    scrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

    auto* container = new QWidget(scrollArea);
    container->setObjectName(QStringLiteral("settingsContainer"));
    auto* containerLayout = new QVBoxLayout(container);
    containerLayout->setContentsMargins(0, 0, 8, 12);
    containerLayout->setSpacing(20);

    containerLayout->addWidget(buildAppearanceSection());
    containerLayout->addWidget(buildTraySection());
    containerLayout->addWidget(buildPluginSection());
    containerLayout->addWidget(buildPluginSettingsSection());
    containerLayout->addWidget(buildPathsSection());
    containerLayout->addWidget(buildAboutSection());
    containerLayout->addWidget(buildResetSection());
    containerLayout->addStretch(1);

    scrollArea->setWidget(container);
    rootLayout->addWidget(scrollArea, 1);

    // 插件启停会改变"谁能提供设置页"：停用时立即重建（见头文件关于生命周期的说明）
    if (m_plugins != nullptr) {
        connect(m_plugins, &PluginManager::pluginDeactivated, this,
                &SettingsPage::rebuildPluginSettings);
        connect(m_plugins, &PluginManager::pluginInitialized, this,
                &SettingsPage::rebuildPluginSettings);
    }
}

QWidget* SettingsPage::buildAppearanceSection()
{
    auto* section = new QWidget(this);
    auto* layout = new QVBoxLayout(section);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(8);

    layout->addWidget(makeSectionTitle(QStringLiteral("外观"), section));
    layout->addWidget(makeDescription(
        QStringLiteral("主题决定配色与控件样式；「跟随系统」会在系统切换深浅色后自动更新。"),
        section));

    auto* row = new QHBoxLayout();
    row->setSpacing(10);

    auto* label = new QLabel(QStringLiteral("主题"), section);
    label->setObjectName(QStringLiteral("mutedLabel"));
    row->addWidget(label);

    m_themeCombo = new QComboBox(section);
    m_themeCombo->addItem(QStringLiteral("跟随系统"));
    m_themeCombo->addItem(QStringLiteral("浅色"));
    m_themeCombo->addItem(QStringLiteral("深色"));
    m_themeCombo->setMinimumWidth(160);

    int index = 0;
    if (m_theme != nullptr) {
        switch (m_theme->mode()) {
        case ThemeMode::Light: index = 1; break;
        case ThemeMode::Dark:  index = 2; break;
        default:               index = 0; break;
        }
    }
    m_themeCombo->setCurrentIndex(index);
    row->addWidget(m_themeCombo);
    row->addStretch(1);

    layout->addLayout(row);

    connect(m_themeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &SettingsPage::applyThemeMode);
    return section;
}

QWidget* SettingsPage::buildTraySection()
{
    auto* section = new QWidget(this);
    auto* layout = new QVBoxLayout(section);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(8);

    layout->addWidget(makeSectionTitle(QStringLiteral("窗口与托盘"), section));
    layout->addWidget(makeDescription(
        QStringLiteral("勾选后关闭/最小化只把窗口收进托盘，后台服务继续运行。"
                       "当前桌面没有托盘时会自动退回「关闭即退出」。"),
        section));

    const bool closeToTray =
        (m_settings == nullptr) || m_settings->value(kCloseToTrayKey, true).toBool();
    const bool minimizeToTray =
        (m_settings == nullptr) || m_settings->value(kMinimizeToTrayKey, true).toBool();

    m_closeToTrayCheck = new QCheckBox(QStringLiteral("关闭窗口时隐藏到托盘"), section);
    m_closeToTrayCheck->setChecked(closeToTray);
    layout->addWidget(m_closeToTrayCheck);

    m_minimizeToTrayCheck = new QCheckBox(QStringLiteral("最小化时隐藏到托盘"), section);
    m_minimizeToTrayCheck->setChecked(minimizeToTray);
    layout->addWidget(m_minimizeToTrayCheck);

    connect(m_closeToTrayCheck, &QCheckBox::toggled, this, [this](bool checked) {
        if (m_settings != nullptr) {
            m_settings->setValue(kCloseToTrayKey, checked);
        }
    });
    connect(m_minimizeToTrayCheck, &QCheckBox::toggled, this, [this](bool checked) {
        if (m_settings != nullptr) {
            m_settings->setValue(kMinimizeToTrayKey, checked);
        }
    });

    return section;
}

QWidget* SettingsPage::buildPluginSection()
{
    auto* section = new QWidget(this);
    auto* layout = new QVBoxLayout(section);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(8);

    layout->addWidget(makeSectionTitle(QStringLiteral("插件"), section));
    layout->addWidget(makeDescription(
        QStringLiteral("Linux 上默认只做逻辑禁用（不 dlclose 插件库），可避免静态对象与 TLS "
                       "析构导致的退出崩溃。开启真正卸载后需要重启程序生效。"),
        section));

    const bool allowUnload =
        (m_settings != nullptr)
        && m_settings->value(kAllowUnloadKey, false).toBool();

    m_allowUnloadCheck =
        new QCheckBox(QStringLiteral("允许在 Linux 上真正卸载插件（重启后生效）"), section);
    m_allowUnloadCheck->setChecked(allowUnload);
    layout->addWidget(m_allowUnloadCheck);

    connect(m_allowUnloadCheck, &QCheckBox::toggled, this, [this](bool checked) {
        if (m_settings != nullptr) {
            m_settings->setValue(kAllowUnloadKey, checked);
        }
        emit notifyRequested(QStringLiteral("插件"),
                             QStringLiteral("该选项将在下次启动时生效。"),
                             0);
    });

#ifdef Q_OS_WIN
    // Windows 上始终真卸载，这个开关没有意义
    m_allowUnloadCheck->setEnabled(false);
    m_allowUnloadCheck->setToolTip(QStringLiteral("Windows 上始终真正卸载，无需配置。"));
#endif

    return section;
}

QWidget* SettingsPage::buildPluginSettingsSection()
{
    auto* section = new QWidget(this);
    auto* layout = new QVBoxLayout(section);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(8);

    layout->addWidget(makeSectionTitle(QStringLiteral("插件设置"), section));
    layout->addWidget(makeDescription(
        QStringLiteral("以下分页由插件自己提供（实现 ISettingsPageProvider）。"
                       "停用插件后对应分区会立即消失。"),
        section));

    m_pluginSettingsLayout = new QVBoxLayout();
    m_pluginSettingsLayout->setContentsMargins(0, 0, 0, 0);
    m_pluginSettingsLayout->setSpacing(10);
    layout->addLayout(m_pluginSettingsLayout);

    m_pluginSettingsEmpty =
        makeDescription(QStringLiteral("当前没有插件提供设置页。"), section);
    layout->addWidget(m_pluginSettingsEmpty);

    rebuildPluginSettings();
    return section;
}

void SettingsPage::rebuildPluginSettings()
{
    if (m_pluginSettingsLayout == nullptr) {
        return;
    }

    // 同步删除而不是 deleteLater：插件停用信号发出时插件本体还活着，
    // 此刻销毁控件是安全的；延迟到事件循环则可能晚于 plugin->shutdown()。
    while (QLayoutItem* item = m_pluginSettingsLayout->takeAt(0)) {
        delete item->widget();
        delete item;
    }

    const QList<PluginManager::SettingsProvider> providers =
        (m_plugins != nullptr) ? m_plugins->settingsProviders()
                               : QList<PluginManager::SettingsProvider>();

    if (m_pluginSettingsEmpty != nullptr) {
        m_pluginSettingsEmpty->setVisible(providers.isEmpty());
    }

    for (const PluginManager::SettingsProvider& item : providers) {
        if (item.provider == nullptr) {
            continue;
        }

        auto* card = new QFrame(this);
        card->setObjectName(QStringLiteral("card"));

        auto* cardLayout = new QVBoxLayout(card);
        cardLayout->setContentsMargins(14, 12, 14, 12);
        cardLayout->setSpacing(8);

        auto* title = new QLabel(item.title.isEmpty() ? item.pluginName : item.title, card);
        title->setObjectName(QStringLiteral("pluginName"));
        cardLayout->addWidget(title);

        auto* hint = new QLabel(QStringLiteral("来自插件 %1").arg(item.pluginName), card);
        hint->setObjectName(QStringLiteral("mutedLabel"));
        cardLayout->addWidget(hint);

        QWidget* settingsWidget = item.provider->createSettingsPage(card);
        if (settingsWidget != nullptr) {
            cardLayout->addWidget(settingsWidget);
        }

        m_pluginSettingsLayout->addWidget(card);
    }
}

QWidget* SettingsPage::createPathRow(const QString& title,
                                     const QString& path,
                                     bool isDirectory)
{
    auto* row = new QWidget(this);
    auto* layout = new QHBoxLayout(row);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(10);

    auto* label = new QLabel(title, row);
    label->setObjectName(QStringLiteral("mutedLabel"));
    label->setMinimumWidth(80);
    layout->addWidget(label);

    auto* value = new QLabel(QDir::toNativeSeparators(path), row);
    value->setObjectName(QStringLiteral("pathValue"));
    value->setTextInteractionFlags(Qt::TextSelectableByMouse);
    value->setWordWrap(true);
    layout->addWidget(value, 1);

    auto* openButton = new QPushButton(isDirectory ? QStringLiteral("打开")
                                                   : QStringLiteral("打开所在目录"),
                                      row);
    openButton->setObjectName(QStringLiteral("textButton"));
    openButton->setCursor(Qt::PointingHandCursor);
    layout->addWidget(openButton);

    // 目录直接打开；文件（如数据库）打开其所在目录，避免用编辑器误开 .db
    connect(openButton, &QPushButton::clicked, this, [this, path, isDirectory]() {
        const QFileInfo info(path);
        if (path.isEmpty() || !info.exists()) {
            emit notifyRequested(QStringLiteral("设置"),
                                 QStringLiteral("路径不存在：%1")
                                     .arg(QDir::toNativeSeparators(path)),
                                 2);
            return;
        }

        const QString target = isDirectory ? path : info.absolutePath();
        QDesktopServices::openUrl(QUrl::fromLocalFile(target));
    });

    return row;
}

QWidget* SettingsPage::buildPathsSection()
{
    auto* section = new QWidget(this);
    auto* layout = new QVBoxLayout(section);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(8);

    layout->addWidget(makeSectionTitle(QStringLiteral("目录与日志"), section));
    layout->addWidget(makeDescription(
        QStringLiteral("数据与日志默认就在程序目录，便于便携使用与就地排查；"
                       "程序目录不可写时会回退到用户目录。"),
        section));

    if (m_paths != nullptr) {
        layout->addWidget(createPathRow(QStringLiteral("数据目录"),
                                        m_paths->dataDir(), true));
        layout->addWidget(createPathRow(QStringLiteral("日志目录"),
                                        m_paths->logDir(), true));
        layout->addWidget(createPathRow(QStringLiteral("插件目录"),
                                        m_paths->pluginsDir(), true));
        layout->addWidget(createPathRow(
            QStringLiteral("数据库"),
            m_paths->databasePath(), false));

        if (m_paths->usedFallback()) {
            auto* warn = makeDescription(
                QStringLiteral("注意：程序目录不可写，已回退到用户目录；"
                               "如需便携模式请用 --portable 或放置 portable.marker。"),
                section);
            warn->setObjectName(QStringLiteral("errorLabel"));
            layout->addWidget(warn);
        }
    } else {
        layout->addWidget(makeDescription(QStringLiteral("路径信息不可用。"), section));
    }

    return section;
}

QWidget* SettingsPage::buildAboutSection()
{
    auto* section = new QWidget(this);
    auto* layout = new QVBoxLayout(section);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(8);

    layout->addWidget(makeSectionTitle(QStringLiteral("关于"), section));

    auto* version = new QLabel(
        QStringLiteral("LiteTools %1 · Qt %2")
            .arg(versionString(), QString::fromLatin1(qVersion())),
        section);
    version->setObjectName(QStringLiteral("mutedLabel"));
    layout->addWidget(version);

    layout->addWidget(makeDescription(
        QStringLiteral("跨平台桌面工具集合：Qt Widgets + 插件化（插件只依赖纯头文件 SDK）。"),
        section));

    return section;
}

QWidget* SettingsPage::buildResetSection()
{
    auto* section = new QWidget(this);
    auto* layout = new QVBoxLayout(section);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(8);

    layout->addWidget(makeSectionTitle(QStringLiteral("重置"), section));
    layout->addWidget(makeDescription(
        QStringLiteral("清空主程序的全部设置（主题、窗口、托盘、插件开关）。"
                       "不会删除插件自己的数据与剪贴板历史。"),
        section));

    auto* button = new QPushButton(QStringLiteral("恢复默认设置"), section);
    button->setCursor(Qt::PointingHandCursor);
    layout->addWidget(button, 0, Qt::AlignLeft);

    connect(button, &QPushButton::clicked, this, &SettingsPage::resetSettings);
    return section;
}

void SettingsPage::applyThemeMode(int index)
{
    if (m_theme == nullptr) {
        return;
    }

    ThemeMode mode = ThemeMode::System;
    if (index == 1) {
        mode = ThemeMode::Light;
    } else if (index == 2) {
        mode = ThemeMode::Dark;
    }

    m_theme->setMode(mode, true);
}

void SettingsPage::resetSettings()
{
    if (m_settings == nullptr) {
        return;
    }

    const QMessageBox::StandardButton answer = QMessageBox::question(
        this,
        QStringLiteral("恢复默认设置"),
        QStringLiteral("将清空主题、窗口、托盘与插件启停设置。\n"
                       "插件数据（如剪贴板历史）与设置页本身不受影响。\n\n确定继续吗？"),
        QMessageBox::Yes | QMessageBox::No,
        QMessageBox::No);

    if (answer != QMessageBox::Yes) {
        return;
    }

    if (!m_settings->resetAll()) {
        emit notifyRequested(QStringLiteral("设置"),
                             QStringLiteral("重置失败，请查看日志。"),
                             3);
        return;
    }

    // 界面上的控件回到默认值；主题在本次运行内保持当前外观，重启后按默认值应用
    {
        const QSignalBlocker themeBlocker(m_themeCombo);
        const QSignalBlocker closeBlocker(m_closeToTrayCheck);
        const QSignalBlocker minimizeBlocker(m_minimizeToTrayCheck);
        const QSignalBlocker unloadBlocker(m_allowUnloadCheck);

        m_themeCombo->setCurrentIndex(0);
        m_closeToTrayCheck->setChecked(true);
        m_minimizeToTrayCheck->setChecked(true);
        m_allowUnloadCheck->setChecked(false);
    }

    emit notifyRequested(QStringLiteral("设置"),
                         QStringLiteral("已恢复默认设置，部分项重启后生效。"),
                         1);
}

} // namespace litetools

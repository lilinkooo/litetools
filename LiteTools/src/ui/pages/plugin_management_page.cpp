#include "pages/plugin_management_page.h"

#include "theme/theme_manager.h"
#include "widgets/switch_button.h"

#include <QAbstractButton>
#include <QDesktopServices>
#include <QDir>
#include <QFileInfo>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QProcess>
#include <QPushButton>
#include <QScrollArea>
#include <QUrl>
#include <QVBoxLayout>

namespace litetools {
namespace {

QString stateText(PluginState state)
{
    switch (state) {
    case PluginState::Discovered:  return QStringLiteral("已发现");
    case PluginState::Loaded:      return QStringLiteral("已加载");
    case PluginState::Initialized: return QStringLiteral("已初始化");
    case PluginState::Active:      return QStringLiteral("运行中");
    case PluginState::Deactivated: return QStringLiteral("已停用");
    case PluginState::Disabled:    return QStringLiteral("已禁用");
    case PluginState::Failed:      return QStringLiteral("加载失败");
    }
    return QStringLiteral("未知");
}

QString capabilitiesText(const PluginDescriptor& descriptor)
{
    if (descriptor.capabilities.isEmpty()) {
        return QStringLiteral("无扩展能力");
    }
    return descriptor.capabilities.join(QStringLiteral(" · "));
}

} // namespace

PluginManagementPage::PluginManagementPage(PluginManager* plugins,
                                           ThemeManager* theme,
                                           QWidget* parent)
    : QWidget(parent)
    , m_plugins(plugins)
    , m_theme(theme)
{
    setObjectName(QStringLiteral("pluginManagementPage"));

    auto* rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(28, 22, 28, 22);
    rootLayout->setSpacing(14);

    auto* headerRow = new QHBoxLayout();
    headerRow->setSpacing(12);

    auto* title = new QLabel(QStringLiteral("插件管理"), this);
    title->setObjectName(QStringLiteral("sectionHeader"));
    headerRow->addWidget(title);
    headerRow->addStretch(1);

    auto* openButton = new QPushButton(QStringLiteral("打开插件目录"), this);
    openButton->setObjectName(QStringLiteral("textButton"));
    openButton->setCursor(Qt::PointingHandCursor);
    connect(openButton, &QPushButton::clicked, this, &PluginManagementPage::openPluginDirectory);
    headerRow->addWidget(openButton);

    rootLayout->addLayout(headerRow);

    m_summaryLabel = new QLabel(this);
    m_summaryLabel->setObjectName(QStringLiteral("mutedLabel"));
    rootLayout->addWidget(m_summaryLabel);

    auto* scrollArea = new QScrollArea(this);
    scrollArea->setObjectName(QStringLiteral("managementScroll"));
    scrollArea->setFrameShape(QFrame::NoFrame);
    scrollArea->setWidgetResizable(true);
    scrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

    auto* container = new QWidget(scrollArea);
    container->setObjectName(QStringLiteral("managementContainer"));
    m_listLayout = new QVBoxLayout(container);
    m_listLayout->setContentsMargins(0, 0, 8, 0);
    m_listLayout->setSpacing(12);
    scrollArea->setWidget(container);

    rootLayout->addWidget(scrollArea, 1);

    refresh();
}

void PluginManagementPage::refresh()
{
    if (m_listLayout == nullptr) {
        return;
    }

    while (QLayoutItem* item = m_listLayout->takeAt(0)) {
        if (QWidget* widget = item->widget()) {
            widget->deleteLater();
        }
        delete item;
    }

    const QList<PluginDescriptor> descriptors = (m_plugins != nullptr)
                                                    ? m_plugins->descriptors()
                                                    : QList<PluginDescriptor>();
    const QList<PluginLoadError> rejected = (m_plugins != nullptr)
                                                ? m_plugins->rejectedPlugins()
                                                : QList<PluginLoadError>();

    int enabledCount = 0;
    int disabledCount = 0;
    for (const PluginDescriptor& descriptor : descriptors) {
        if (descriptor.state == PluginState::Disabled) {
            ++disabledCount;
        } else {
            ++enabledCount;
        }
    }

    if (m_summaryLabel != nullptr) {
        m_summaryLabel->setText(
            QStringLiteral("共 %1 个插件：启用 %2 · 禁用 %3")
                .arg(descriptors.size())
                .arg(enabledCount)
                .arg(disabledCount));
    }

    if (descriptors.isEmpty() && rejected.isEmpty()) {
        auto* empty = new QLabel(
            QStringLiteral("还没有发现任何插件。\n把插件动态库放入 plugins/ 目录后重启即可。"),
            this);
        empty->setObjectName(QStringLiteral("emptyState"));
        empty->setAlignment(Qt::AlignCenter);
        empty->setWordWrap(true);
        empty->setMinimumHeight(160);
        m_listLayout->addWidget(empty);
        m_listLayout->addStretch(1);
        return;
    }

    for (const PluginDescriptor& descriptor : descriptors) {
        m_listLayout->addWidget(createPluginCard(descriptor));
    }

    // 被拒绝的候选（不是插件 / API 不匹配 / 缺依赖等）不在 descriptors 里，
    // 单独列一段，避免"放了插件却没反应"时无从排查。
    if (!rejected.isEmpty()) {
        auto* failedHeader = new QLabel(QStringLiteral("加载失败的候选"), this);
        failedHeader->setObjectName(QStringLiteral("sectionHeader"));
        m_listLayout->addWidget(failedHeader);

        for (const PluginLoadError& error : rejected) {
            auto* card = new QFrame(this);
            card->setObjectName(QStringLiteral("card"));

            auto* column = new QVBoxLayout(card);
            column->setContentsMargins(16, 12, 16, 12);
            column->setSpacing(4);

            auto* fileLabel = new QLabel(QFileInfo(error.filePath).fileName(), card);
            fileLabel->setObjectName(QStringLiteral("pluginName"));
            column->addWidget(fileLabel);

            auto* detail = new QLabel(error.message, card);
            detail->setObjectName(QStringLiteral("errorLabel"));
            detail->setWordWrap(true);
            column->addWidget(detail);

            m_listLayout->addWidget(card);
        }
    }

    m_listLayout->addStretch(1);
}

QWidget* PluginManagementPage::createPluginCard(const PluginDescriptor& descriptor)
{
    auto* card = new QFrame(this);
    card->setObjectName(QStringLiteral("card"));
    card->setMinimumHeight(86);

    auto* row = new QHBoxLayout(card);
    row->setContentsMargins(16, 12, 16, 12);
    row->setSpacing(12);

    auto* textColumn = new QVBoxLayout();
    textColumn->setSpacing(4);

    auto* name = new QLabel(descriptor.metadata.name, card);
    name->setObjectName(QStringLiteral("pluginName"));
    QFont nameFont = name->font();
    nameFont.setPixelSize(m_theme != nullptr
                              ? m_theme->metric(QStringLiteral("font-lg"), 16)
                              : 16);
    nameFont.setBold(true);
    name->setFont(nameFont);
    textColumn->addWidget(name);

    const QString meta = QStringLiteral("%1 · v%2 · %3 · %4")
                             .arg(descriptor.id,
                                  descriptor.metadata.version,
                                  stateText(descriptor.state),
                                  capabilitiesText(descriptor));
    auto* metaLabel = new QLabel(meta, card);
    metaLabel->setObjectName(QStringLiteral("mutedLabel"));
    metaLabel->setWordWrap(true);
    textColumn->addWidget(metaLabel);

    if (!descriptor.errorMessage.isEmpty()) {
        auto* errorLabel = new QLabel(descriptor.errorMessage, card);
        errorLabel->setObjectName(QStringLiteral("errorLabel"));
        errorLabel->setWordWrap(true);
        textColumn->addWidget(errorLabel);
    }

    row->addLayout(textColumn, 1);

    auto* toggle = new SwitchButton(m_theme, card);
    toggle->setChecked(descriptor.state != PluginState::Disabled);
    toggle->setToolTip(QStringLiteral("启用 / 禁用该插件"));
    const QString pluginId = descriptor.id;
    connect(toggle, &QAbstractButton::toggled, this, [this, pluginId](bool checked) {
        togglePlugin(pluginId, checked);
    });
    row->addWidget(toggle, 0, Qt::AlignVCenter);

    return card;
}

void PluginManagementPage::togglePlugin(const QString& pluginId, bool enabled)
{
    if (m_plugins == nullptr) {
        return;
    }

    QString error;
    if (!m_plugins->setPluginEnabled(pluginId, enabled, &error)) {
        emit notifyRequested(QStringLiteral("插件操作失败"), error, 3);
    } else {
        emit notifyRequested(QStringLiteral("插件状态已更新"),
                             enabled ? QStringLiteral("已启用 %1").arg(pluginId)
                                     : QStringLiteral("已禁用 %1").arg(pluginId),
                             1);
    }

    refresh();
}

void PluginManagementPage::openPluginDirectory()
{
    if (m_plugins == nullptr) {
        return;
    }

    const QString directory = m_plugins->pluginDirectory();
    if (directory.isEmpty() || !QDir(directory).exists()) {
        emit notifyRequested(QStringLiteral("插件目录不存在"),
                             QStringLiteral("未找到插件目录：%1").arg(directory),
                             2);
        return;
    }

#ifdef Q_OS_WIN
    // QDesktopServices 在部分机器上依赖注册表默认动词，失败率较高；
    // 直接用 explorer.exe 打开目录最稳。
    QProcess::startDetached(QStringLiteral("explorer.exe"),
                            {QDir::toNativeSeparators(directory)});
#else
    QDesktopServices::openUrl(QUrl::fromLocalFile(directory));
#endif
}

} // namespace litetools

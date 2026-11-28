#include "nav/side_nav.h"

#include "page_ids.h"
#include "plugin/page_registry.h"
#include "theme/theme_manager.h"

#include <QAbstractButton>
#include <QFontMetrics>
#include <QLabel>
#include <QPainter>
#include <QVBoxLayout>

namespace litetools {
namespace {

/*!
    导航项：自绘选中态与悬停态。

    不引入独立文件，因为它是 SideNav 的内部实现细节；
    没有新增信号，所以不需要 Q_OBJECT。
*/
class NavItem : public QAbstractButton
{
public:
    NavItem(const QString& pageId, const QString& title, ThemeManager* theme, QWidget* parent)
        : QAbstractButton(parent)
        , m_pageId(pageId)
        , m_title(title)
        , m_theme(theme)
    {
        setCheckable(false);
        setCursor(Qt::PointingHandCursor);
        setFocusPolicy(Qt::NoFocus);
        setFixedHeight(34);
        setAttribute(Qt::WA_Hover, true);
        setToolTip(title);

        if (m_theme != nullptr) {
            connect(m_theme, &ThemeManager::themeChanged, this, [this]() { update(); });
        }
    }

    QString pageId() const { return m_pageId; }

    void setSelected(bool selected)
    {
        if (m_selected == selected) {
            return;
        }
        m_selected = selected;
        update();
    }

protected:
    void paintEvent(QPaintEvent* event) override
    {
        Q_UNUSED(event)

        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing, true);

        const QRectF itemRect = rect().adjusted(4, 2, -4, -2);

        QColor background = Qt::transparent;
        QColor textColor = palette().color(QPalette::WindowText);

        if (m_theme != nullptr) {
            textColor = m_theme->color(QStringLiteral("text-secondary"), textColor);
            if (m_selected) {
                background = m_theme->color(QStringLiteral("bg-selected"));
                textColor = m_theme->color(QStringLiteral("text-primary"), textColor);
            } else if (underMouse()) {
                background = m_theme->color(QStringLiteral("bg-hover"));
                textColor = m_theme->color(QStringLiteral("text-primary"), textColor);
            }
        }

        if (background.alpha() > 0) {
            painter.setPen(Qt::NoPen);
            painter.setBrush(background);
            painter.drawRoundedRect(itemRect, 6, 6);
        }

        if (m_selected && m_theme != nullptr) {
            painter.setPen(Qt::NoPen);
            painter.setBrush(m_theme->color(QStringLiteral("accent")));
            painter.drawRoundedRect(QRectF(itemRect.left() + 2, itemRect.center().y() - 8,
                                           3, 16),
                                    1.5, 1.5);
        }

        QFont textFont = font();
        textFont.setPixelSize(m_theme != nullptr
                                  ? m_theme->metric(QStringLiteral("font-md"), 13)
                                  : 13);
        painter.setFont(textFont);
        painter.setPen(textColor);

        const QRect textRect = rect().adjusted(20, 0, -12, 0);
        const QString elided = QFontMetrics(textFont).elidedText(
            m_title, Qt::ElideRight, textRect.width());
        painter.drawText(textRect, Qt::AlignVCenter | Qt::AlignLeft, elided);
    }

    void enterEvent(QEvent* event) override
    {
        QAbstractButton::enterEvent(event);
        update();
    }

    void leaveEvent(QEvent* event) override
    {
        QAbstractButton::leaveEvent(event);
        update();
    }

private:
    QString m_pageId;
    QString m_title;
    ThemeManager* m_theme = nullptr;
    bool m_selected = false;
};

} // namespace

SideNav::SideNav(PageRegistry* registry, ThemeManager* theme, QWidget* parent)
    : QWidget(parent)
    , m_registry(registry)
    , m_theme(theme)
{
    setObjectName(QStringLiteral("sideNav"));
    setFixedWidth(208);

    m_layout = new QVBoxLayout(this);
    m_layout->setContentsMargins(8, 12, 8, 12);
    m_layout->setSpacing(2);

    auto* header = new QLabel(QStringLiteral("工具"), this);
    QFont headerFont = header->font();
    headerFont.setPixelSize(m_theme != nullptr
                                ? m_theme->metric(QStringLiteral("font-sm"), 12)
                                : 12);
    headerFont.setBold(true);
    header->setFont(headerFont);
    header->setContentsMargins(12, 0, 0, 6);
    header->setObjectName(QStringLiteral("navHeader"));
    m_layout->addWidget(header);
    m_layout->addStretch(1);

    if (m_theme != nullptr) {
        connect(m_theme, &ThemeManager::themeChanged, this, [this]() { update(); });
    }
}

void SideNav::rebuild()
{
    // 清空旧项（保留头部与末尾弹簧）
    while (m_layout->count() > 0) {
        QLayoutItem* item = m_layout->takeAt(0);
        if (item == nullptr) {
            break;
        }
        if (QWidget* widget = item->widget()) {
            widget->deleteLater();
        }
        delete item;
    }
    m_items.clear();

    auto* header = new QLabel(QStringLiteral("工具"), this);
    QFont headerFont = header->font();
    headerFont.setPixelSize(m_theme != nullptr
                                ? m_theme->metric(QStringLiteral("font-sm"), 12)
                                : 12);
    headerFont.setBold(true);
    header->setFont(headerFont);
    header->setContentsMargins(12, 0, 0, 6);
    header->setObjectName(QStringLiteral("navHeader"));
    m_layout->addWidget(header);

    const QList<PageRegistry::Page> pages = (m_registry != nullptr)
                                                ? m_registry->pages()
                                                : QList<PageRegistry::Page>();

    if (pages.isEmpty()) {
        auto* empty = new QLabel(QStringLiteral("暂无插件页面"), this);
        empty->setContentsMargins(12, 4, 12, 4);
        empty->setWordWrap(true);
        empty->setObjectName(QStringLiteral("navEmpty"));
        m_layout->addWidget(empty);
    } else {
        for (const PageRegistry::Page& page : pages) {
            auto* item = new NavItem(page.descriptor.id, page.descriptor.title, m_theme, this);
            item->setSelected(page.descriptor.id == m_currentPageId);
            connect(item, &QAbstractButton::clicked, this, [this, id = page.descriptor.id]() {
                emit pageActivated(id);
            });
            m_layout->addWidget(item);
            m_items.insert(page.descriptor.id, item);
        }
    }

    m_layout->addStretch(1);

    // 宿主内置页面：插件管理与设置。始终存在，不依赖任何插件。
    const QString hostPageId = QString::fromLatin1(kPluginManagementPageId);
    auto* hostItem = new NavItem(hostPageId, QStringLiteral("插件管理"), m_theme, this);
    hostItem->setSelected(hostPageId == m_currentPageId);
    connect(hostItem, &QAbstractButton::clicked, this, [this, hostPageId]() {
        emit pageActivated(hostPageId);
    });
    m_layout->addWidget(hostItem);
    m_items.insert(hostPageId, hostItem);

    const QString settingsPageId = QString::fromLatin1(kSettingsPageId);
    auto* settingsItem = new NavItem(settingsPageId, QStringLiteral("设置"), m_theme, this);
    settingsItem->setSelected(settingsPageId == m_currentPageId);
    connect(settingsItem, &QAbstractButton::clicked, this, [this, settingsPageId]() {
        emit pageActivated(settingsPageId);
    });
    m_layout->addWidget(settingsItem);
    m_items.insert(settingsPageId, settingsItem);
}

void SideNav::setCurrentPage(const QString& pageId)
{
    m_currentPageId = pageId;
    for (auto it = m_items.begin(); it != m_items.end(); ++it) {
        if (auto* item = dynamic_cast<NavItem*>(it.value())) {
            item->setSelected(it.key() == pageId);
        }
    }
}

void SideNav::paintEvent(QPaintEvent* event)
{
    Q_UNUSED(event)

    QPainter painter(this);
    const QColor background = (m_theme != nullptr)
                                  ? m_theme->color(QStringLiteral("bg-surface"))
                                  : palette().color(QPalette::Window);
    const QColor border = (m_theme != nullptr)
                              ? m_theme->color(QStringLiteral("border-subtle"))
                              : palette().color(QPalette::Mid);

    painter.fillRect(rect(), background);
    painter.setPen(border);
    painter.drawLine(width() - 1, 0, width() - 1, height());
}

} // namespace litetools

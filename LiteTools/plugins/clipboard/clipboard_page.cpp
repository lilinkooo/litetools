#include "clipboard_page.h"

#include <QAction>
#include <QCheckBox>
#include <QDateTime>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QListWidgetItem>
#include <QMenu>
#include <QPushButton>
#include <QShowEvent>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QTimer>
#include <QVBoxLayout>

namespace {

QString makePreview(const QString& text)
{
    QString preview = text;
    preview.replace(QLatin1Char('\n'), QLatin1Char(' '));
    preview.replace(QLatin1Char('\r'), QLatin1Char(' '));
    preview.replace(QLatin1Char('\t'), QLatin1Char(' '));
    preview = preview.simplified();
    if (preview.size() > 160) {
        preview = preview.left(160) + QStringLiteral("…");
    }
    return preview;
}

} // namespace

ClipboardPage::ClipboardPage(ClipboardPageHost* host, QWidget* parent)
    : QWidget(parent)
    , m_host(host)
{
    setObjectName(QStringLiteral("clipboardPage"));

    auto* rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(24, 20, 24, 20);
    rootLayout->setSpacing(12);

    auto* headerRow = new QHBoxLayout();
    headerRow->setSpacing(12);

    auto* title = new QLabel(QStringLiteral("剪贴板历史"), this);
    title->setObjectName(QStringLiteral("sectionHeader"));
    headerRow->addWidget(title);
    headerRow->addStretch(1);

    auto* clearButton = new QPushButton(QStringLiteral("清空"), this);
    clearButton->setObjectName(QStringLiteral("textButton"));
    clearButton->setCursor(Qt::PointingHandCursor);
    headerRow->addWidget(clearButton);

    rootLayout->addLayout(headerRow);

    m_searchEdit = new QLineEdit(this);
    m_searchEdit->setPlaceholderText(QStringLiteral("搜索历史内容…"));
    m_searchEdit->setClearButtonEnabled(true);
    rootLayout->addWidget(m_searchEdit);

    m_list = new QListWidget(this);
    m_list->setObjectName(QStringLiteral("clipboardList"));
    m_list->setSelectionMode(QAbstractItemView::SingleSelection);
    m_list->setContextMenuPolicy(Qt::CustomContextMenu);
    m_list->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    rootLayout->addWidget(m_list, 1);

    m_emptyLabel = new QLabel(
        QStringLiteral("还没有记录。\n复制任意文本后回到这里看看。"), this);
    m_emptyLabel->setObjectName(QStringLiteral("emptyState"));
    m_emptyLabel->setAlignment(Qt::AlignCenter);
    m_emptyLabel->setWordWrap(true);
    rootLayout->addWidget(m_emptyLabel, 1);

    auto* settingsRow = new QHBoxLayout();
    settingsRow->setSpacing(10);

    auto* maxLabel = new QLabel(QStringLiteral("最多保留"), this);
    maxLabel->setObjectName(QStringLiteral("mutedLabel"));
    settingsRow->addWidget(maxLabel);

    m_maxItemsSpin = new QSpinBox(this);
    m_maxItemsSpin->setRange(10, 2000);
    m_maxItemsSpin->setSingleStep(50);
    m_maxItemsSpin->setSuffix(QStringLiteral(" 条"));
    settingsRow->addWidget(m_maxItemsSpin);

    m_ignoreDuplicatesCheck = new QCheckBox(QStringLiteral("忽略连续重复"), this);
    settingsRow->addWidget(m_ignoreDuplicatesCheck);

    m_monitoringCheck = new QCheckBox(QStringLiteral("记录剪贴板"), this);
    settingsRow->addWidget(m_monitoringCheck);

    settingsRow->addStretch(1);
    rootLayout->addLayout(settingsRow);

    m_searchTimer = new QTimer(this);
    m_searchTimer->setSingleShot(true);
    m_searchTimer->setInterval(200);

    connect(m_searchTimer, &QTimer::timeout, this, &ClipboardPage::refresh);
    connect(m_searchEdit, &QLineEdit::textChanged, this, [this]() { m_searchTimer->start(); });
    connect(m_list, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem*) {
        copyCurrent();
    });
    connect(m_list, &QWidget::customContextMenuRequested,
            this, &ClipboardPage::showContextMenu);
    connect(clearButton, &QPushButton::clicked, this, [this]() {
        if (m_host != nullptr) {
            m_host->clearAll();
        }
        refresh();
    });
    connect(m_maxItemsSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int value) {
        if (m_host != nullptr) {
            m_host->setMaxItems(value);
            refresh();
        }
    });
    connect(m_ignoreDuplicatesCheck, &QCheckBox::toggled, this, [this](bool checked) {
        if (m_host != nullptr) {
            m_host->setIgnoreDuplicates(checked);
        }
    });
    connect(m_monitoringCheck, &QCheckBox::toggled, this, [this](bool checked) {
        if (m_host != nullptr) {
            m_host->setMonitoring(checked);
        }
    });

    if (m_host != nullptr) {
        const QSignalBlocker spinBlocker(m_maxItemsSpin);
        const QSignalBlocker duplicateBlocker(m_ignoreDuplicatesCheck);
        const QSignalBlocker monitoringBlocker(m_monitoringCheck);
        m_maxItemsSpin->setValue(m_host->maxItems());
        m_ignoreDuplicatesCheck->setChecked(m_host->ignoreDuplicates());
        m_monitoringCheck->setChecked(m_host->monitoring());
    }

    refresh();
}

void ClipboardPage::refresh()
{
    if (m_host == nullptr || m_list == nullptr) {
        return;
    }

    const QList<ClipboardEntry> entries = m_host->entries(m_searchEdit->text());

    m_list->clear();
    for (const ClipboardEntry& entry : entries) {
        const QString time = QDateTime::fromSecsSinceEpoch(entry.createdAt)
                                 .toString(QStringLiteral("MM-dd HH:mm"));
        const QString prefix = entry.pinned ? QStringLiteral("★ ") : QString();
        auto* item = new QListWidgetItem(
            QStringLiteral("%1%2    (%3)").arg(prefix, makePreview(entry.text), time),
            m_list);
        item->setData(Qt::UserRole, entry.id);
        item->setData(Qt::UserRole + 1, entry.pinned);
        item->setToolTip(entry.text.left(4000));
    }

    const bool isEmpty = entries.isEmpty();
    m_list->setVisible(!isEmpty);
    m_emptyLabel->setVisible(isEmpty);
}

void ClipboardPage::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);
    refresh();
}

qint64 ClipboardPage::currentEntryId() const
{
    if (m_list == nullptr) {
        return 0;
    }
    const QListWidgetItem* item = m_list->currentItem();
    if (item == nullptr) {
        return 0;
    }
    return item->data(Qt::UserRole).toLongLong();
}

void ClipboardPage::copyCurrent()
{
    const qint64 id = currentEntryId();
    if (id == 0 || m_host == nullptr) {
        return;
    }
    m_host->copyEntry(id);
}

void ClipboardPage::togglePinCurrent()
{
    const qint64 id = currentEntryId();
    if (id == 0 || m_host == nullptr) {
        return;
    }
    const QListWidgetItem* item = m_list->currentItem();
    const bool pinned = (item != nullptr) && item->data(Qt::UserRole + 1).toBool();
    m_host->setPinned(id, !pinned);
    refresh();
}

void ClipboardPage::deleteCurrent()
{
    const qint64 id = currentEntryId();
    if (id == 0 || m_host == nullptr) {
        return;
    }
    m_host->removeEntry(id);
    refresh();
}

void ClipboardPage::showContextMenu(const QPoint& position)
{
    QListWidgetItem* item = m_list->itemAt(position);
    if (item == nullptr) {
        return;
    }
    m_list->setCurrentItem(item);

    QMenu menu(this);
    QAction* copyAction = menu.addAction(QStringLiteral("复制"));
    const bool pinned = item->data(Qt::UserRole + 1).toBool();
    QAction* pinAction = menu.addAction(pinned ? QStringLiteral("取消置顶")
                                               : QStringLiteral("置顶"));
    menu.addSeparator();
    QAction* deleteAction = menu.addAction(QStringLiteral("删除"));

    QAction* chosen = menu.exec(m_list->viewport()->mapToGlobal(position));
    if (chosen == copyAction) {
        copyCurrent();
    } else if (chosen == pinAction) {
        togglePinCurrent();
    } else if (chosen == deleteAction) {
        deleteCurrent();
    }
}

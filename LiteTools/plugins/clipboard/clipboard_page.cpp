#include "clipboard_page.h"

#include "clipboard_text.h"

#include <QAction>
#include <QCheckBox>
#include <QEvent>
#include <QHBoxLayout>
#include <QKeySequenceEdit>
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

    auto* openPanelButton = new QPushButton(QStringLiteral("打开面板"), this);
    openPanelButton->setObjectName(QStringLiteral("textButton"));
    openPanelButton->setCursor(Qt::PointingHandCursor);
    headerRow->addWidget(openPanelButton);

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

    auto* hotkeyRow = new QHBoxLayout();
    hotkeyRow->setSpacing(10);

    auto* hotkeyLabel = new QLabel(QStringLiteral("唤出快捷键"), this);
    hotkeyLabel->setObjectName(QStringLiteral("mutedLabel"));
    hotkeyRow->addWidget(hotkeyLabel);

    m_hotkeyEdit = new QKeySequenceEdit(this);
    m_hotkeyEdit->setObjectName(QStringLiteral("hotkeyEdit"));
    m_hotkeyEdit->setMaximumWidth(180);
    hotkeyRow->addWidget(m_hotkeyEdit);

    auto* resetHotkeyButton = new QPushButton(QStringLiteral("恢复默认"), this);
    resetHotkeyButton->setObjectName(QStringLiteral("textButton"));
    resetHotkeyButton->setCursor(Qt::PointingHandCursor);
    hotkeyRow->addWidget(resetHotkeyButton);

    auto* disableHotkeyButton = new QPushButton(QStringLiteral("禁用"), this);
    disableHotkeyButton->setObjectName(QStringLiteral("textButton"));
    disableHotkeyButton->setCursor(Qt::PointingHandCursor);
    hotkeyRow->addWidget(disableHotkeyButton);

    m_hotkeyStatusLabel = new QLabel(this);
    m_hotkeyStatusLabel->setObjectName(QStringLiteral("mutedLabel"));
    m_hotkeyStatusLabel->setWordWrap(true);
    hotkeyRow->addWidget(m_hotkeyStatusLabel, 1);

    rootLayout->addLayout(hotkeyRow);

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
    connect(m_hotkeyEdit, &QKeySequenceEdit::editingFinished, this, [this]() {
        if (m_host == nullptr) {
            return;
        }

        QKeySequence sequence = m_hotkeyEdit->keySequence();
        if (sequence.count() > 1) {
            // 全局快捷键只接受单组组合键（多段序列无法注册）
            sequence = QKeySequence(sequence[0]);
            const QSignalBlocker blocker(m_hotkeyEdit);
            m_hotkeyEdit->setKeySequence(sequence);
        }

        // 录制结束：恢复注册并立即应用新组合
        m_host->setHotkeySuspended(false);
        if (!m_host->setPanelHotkey(sequence)) {
            const QSignalBlocker blocker(m_hotkeyEdit);
            m_hotkeyEdit->setKeySequence(m_host->panelHotkey());
        }
        updateHotkeyStatus();
    });
    connect(resetHotkeyButton, &QPushButton::clicked, this, [this]() {
        if (m_host == nullptr) {
            return;
        }

        const QKeySequence defaultKey(QStringLiteral("Ctrl+Alt+V"));
        {
            const QSignalBlocker blocker(m_hotkeyEdit);
            m_hotkeyEdit->setKeySequence(defaultKey);
        }
        m_host->setHotkeySuspended(false);
        m_host->setPanelHotkey(defaultKey);
        updateHotkeyStatus();
    });
    connect(openPanelButton, &QPushButton::clicked, this, [this]() {
        if (m_host != nullptr) {
            m_host->showQuickPanel();
        }
    });
    connect(disableHotkeyButton, &QPushButton::clicked, this, [this]() {
        if (m_host == nullptr) {
            return;
        }

        {
            const QSignalBlocker blocker(m_hotkeyEdit);
            m_hotkeyEdit->setKeySequence(QKeySequence());
        }
        m_host->setHotkeySuspended(false);
        m_host->setPanelHotkey(QKeySequence());
        updateHotkeyStatus();
    });

    if (m_host != nullptr) {
        const QSignalBlocker spinBlocker(m_maxItemsSpin);
        const QSignalBlocker duplicateBlocker(m_ignoreDuplicatesCheck);
        const QSignalBlocker monitoringBlocker(m_monitoringCheck);
        const QSignalBlocker hotkeyBlocker(m_hotkeyEdit);
        m_maxItemsSpin->setValue(m_host->maxItems());
        m_ignoreDuplicatesCheck->setChecked(m_host->ignoreDuplicates());
        m_monitoringCheck->setChecked(m_host->monitoring());
        m_hotkeyEdit->setKeySequence(m_host->panelHotkey());
        m_hotkeyEdit->installEventFilter(this);

        const bool hotkeySupported = m_host->hotkeySupported();
        m_hotkeyEdit->setEnabled(hotkeySupported);
        resetHotkeyButton->setEnabled(hotkeySupported);
        disableHotkeyButton->setEnabled(hotkeySupported);
        if (!hotkeySupported) {
            const QString hint =
                QStringLiteral("当前会话不支持全局快捷键；可用「打开面板」手动唤起。");
            m_hotkeyEdit->setToolTip(hint);
            resetHotkeyButton->setToolTip(hint);
            disableHotkeyButton->setToolTip(hint);
        }
        updateHotkeyStatus();
    }

    refresh();
}

void ClipboardPage::detachHost()
{
    m_host = nullptr;
    if (m_hotkeyEdit != nullptr) {
        m_hotkeyEdit->setEnabled(false);
    }
}

void ClipboardPage::refresh()
{
    if (m_host == nullptr || m_list == nullptr) {
        return;
    }

    const QList<ClipboardEntry> entries = m_host->entries(m_searchEdit->text());

    m_list->clear();
    for (const ClipboardEntry& entry : entries) {
        const QString time = clipboard_text::timeLabel(entry.createdAt);
        const QString prefix = entry.pinned ? QStringLiteral("★ ") : QString();
        auto* item = new QListWidgetItem(
            QStringLiteral("%1%2    (%3)")
                .arg(prefix, clipboard_text::preview(entry.text, 160), time),
            m_list);
        item->setData(Qt::UserRole, entry.id);
        item->setData(Qt::UserRole + 1, entry.pinned);
        item->setToolTip(entry.text.left(4000));
    }

    const bool isEmpty = entries.isEmpty();
    m_list->setVisible(!isEmpty);
    m_emptyLabel->setVisible(isEmpty);

    updateHotkeyStatus();
}

void ClipboardPage::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);

    if (m_host != nullptr && m_hotkeyEdit != nullptr) {
        const QSignalBlocker blocker(m_hotkeyEdit);
        m_hotkeyEdit->setKeySequence(m_host->panelHotkey());
    }

    refresh();
}

bool ClipboardPage::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == m_hotkeyEdit && m_host != nullptr) {
        if (event->type() == QEvent::FocusIn) {
            // 录制新快捷键时暂停全局注册：否则按下旧组合会直接把面板弹出来
            m_host->setHotkeySuspended(true);
            updateHotkeyStatus();
        } else if (event->type() == QEvent::FocusOut) {
            m_host->setHotkeySuspended(false);
            updateHotkeyStatus();
        }
    }

    return QWidget::eventFilter(watched, event);
}

void ClipboardPage::updateHotkeyStatus()
{
    if (m_hotkeyStatusLabel != nullptr && m_host != nullptr) {
        m_hotkeyStatusLabel->setText(m_host->hotkeyStatus());
    }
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

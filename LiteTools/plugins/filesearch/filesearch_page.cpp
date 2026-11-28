#include "filesearch_page.h"

#include "filesearch_engine.h"
#include "filesearch_format.h"
#include "filesearch_host.h"
#include "filesearch_model.h"

#include <QAction>
#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QDesktopServices>
#include <QDir>
#include <QEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QKeySequenceEdit>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QProcess>
#include <QProgressBar>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QTableView>
#include <QUrl>
#include <QVBoxLayout>

namespace {

//! 范围内多个目录的显示分隔符
const QChar kRootSeparator = QLatin1Char(';');

} // namespace

FileSearchPage::FileSearchPage(FileSearchHost* host, QWidget* parent)
    : QWidget(parent)
    , m_host(host)
{
    buildUi();
    connectSignals();
    loadPreferences();
    updateEmptyState();
}

void FileSearchPage::buildUi()
{
    setObjectName(QStringLiteral("fileSearchPage"));

    auto* rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(24, 20, 24, 20);
    rootLayout->setSpacing(10);

    // ---------------------------------------------------------------- 标题行
    auto* headerRow = new QHBoxLayout();
    headerRow->setSpacing(12);

    auto* title = new QLabel(QStringLiteral("文件搜索"), this);
    title->setObjectName(QStringLiteral("sectionHeader"));
    headerRow->addWidget(title);
    headerRow->addStretch(1);

    m_panelButton = new QPushButton(QStringLiteral("打开面板"), this);
    m_panelButton->setObjectName(QStringLiteral("textButton"));
    m_panelButton->setCursor(Qt::PointingHandCursor);
    headerRow->addWidget(m_panelButton);

    m_clearButton = new QPushButton(QStringLiteral("清空结果"), this);
    m_clearButton->setObjectName(QStringLiteral("textButton"));
    m_clearButton->setCursor(Qt::PointingHandCursor);
    headerRow->addWidget(m_clearButton);

    rootLayout->addLayout(headerRow);

    // ---------------------------------------------------------------- 范围行
    auto* scopeRow = new QHBoxLayout();
    scopeRow->setSpacing(10);

    auto* scopeLabel = new QLabel(QStringLiteral("搜索范围"), this);
    scopeLabel->setObjectName(QStringLiteral("mutedLabel"));
    scopeRow->addWidget(scopeLabel);

    m_scopeEdit = new QLineEdit(this);
    m_scopeEdit->setObjectName(QStringLiteral("fileSearchScope"));
    m_scopeEdit->setPlaceholderText(
        QStringLiteral("文件夹路径，多个用 ; 分隔（例如 D:\\work; E:\\docs）"));
    scopeRow->addWidget(m_scopeEdit, 1);

    m_browseButton = new QPushButton(QStringLiteral("浏览…"), this);
    scopeRow->addWidget(m_browseButton);

    m_recentButton = new QPushButton(QStringLiteral("最近 ▾"), this);
    m_recentButton->setCursor(Qt::PointingHandCursor);
    scopeRow->addWidget(m_recentButton);

    rootLayout->addLayout(scopeRow);

    // -------------------------------------------------------------- 关键字行
    auto* queryRow = new QHBoxLayout();
    queryRow->setSpacing(10);

    m_keywordEdit = new QLineEdit(this);
    m_keywordEdit->setObjectName(QStringLiteral("fileSearchKeyword"));
    m_keywordEdit->setPlaceholderText(
        QStringLiteral("文件名关键字，支持 * 与 ? 通配符；留空则按类型/扩展名列举"));
    m_keywordEdit->setClearButtonEnabled(true);
    queryRow->addWidget(m_keywordEdit, 1);

    m_searchButton = new QPushButton(QStringLiteral("搜索"), this);
    m_searchButton->setObjectName(QStringLiteral("primaryButton"));
    m_searchButton->setCursor(Qt::PointingHandCursor);
    m_searchButton->setAutoDefault(false);
    queryRow->addWidget(m_searchButton);

    m_stopButton = new QPushButton(QStringLiteral("停止"), this);
    m_stopButton->setCursor(Qt::PointingHandCursor);
    m_stopButton->setAutoDefault(false);
    m_stopButton->setEnabled(false);
    queryRow->addWidget(m_stopButton);

    rootLayout->addLayout(queryRow);

    // ---------------------------------------------------------------- 过滤行
    auto* filterRow = new QHBoxLayout();
    filterRow->setSpacing(10);

    auto* typeLabel = new QLabel(QStringLiteral("类型"), this);
    typeLabel->setObjectName(QStringLiteral("mutedLabel"));
    filterRow->addWidget(typeLabel);

    m_typeCombo = new QComboBox(this);
    m_typeCombo->addItem(QStringLiteral("文件与文件夹"));
    m_typeCombo->addItem(QStringLiteral("仅文件"));
    m_typeCombo->addItem(QStringLiteral("仅文件夹"));
    m_typeCombo->setMinimumWidth(130);
    filterRow->addWidget(m_typeCombo);

    auto* extensionsLabel = new QLabel(QStringLiteral("扩展名"), this);
    extensionsLabel->setObjectName(QStringLiteral("mutedLabel"));
    filterRow->addWidget(extensionsLabel);

    m_extensionsEdit = new QLineEdit(this);
    m_extensionsEdit->setPlaceholderText(QStringLiteral("png;jpg（空=全部）"));
    m_extensionsEdit->setMaximumWidth(170);
    filterRow->addWidget(m_extensionsEdit);

    m_hiddenCheck = new QCheckBox(QStringLiteral("包含隐藏项"), this);
    filterRow->addWidget(m_hiddenCheck);

    m_caseCheck = new QCheckBox(QStringLiteral("区分大小写"), this);
    filterRow->addWidget(m_caseCheck);

    auto* limitLabel = new QLabel(QStringLiteral("最多结果"), this);
    limitLabel->setObjectName(QStringLiteral("mutedLabel"));
    filterRow->addWidget(limitLabel);

    m_limitSpin = new QSpinBox(this);
    m_limitSpin->setRange(FileSearchPreferences::kMinResults,
                          FileSearchPreferences::kMaxResults);
    m_limitSpin->setSingleStep(1000);
    m_limitSpin->setSuffix(QStringLiteral(" 条"));
    m_limitSpin->setMaximumWidth(120);
    filterRow->addWidget(m_limitSpin);

    filterRow->addStretch(1);
    rootLayout->addLayout(filterRow);

    // ---------------------------------------------------------------- 排除行
    auto* excludeRow = new QHBoxLayout();
    excludeRow->setSpacing(10);

    auto* excludeLabel = new QLabel(QStringLiteral("排除"), this);
    excludeLabel->setObjectName(QStringLiteral("mutedLabel"));
    excludeRow->addWidget(excludeLabel);

    m_excludesEdit = new QLineEdit(this);
    m_excludesEdit->setPlaceholderText(
        QStringLiteral("按名称排除，如 node_modules;.git;*.tmp（目录会整棵跳过）"));
    m_excludesEdit->setClearButtonEnabled(true);
    excludeRow->addWidget(m_excludesEdit, 1);

    rootLayout->addLayout(excludeRow);

    // -------------------------------------------------------------- 快捷键行
    auto* hotkeyRow = new QHBoxLayout();
    hotkeyRow->setSpacing(10);

    auto* hotkeyLabel = new QLabel(QStringLiteral("唤出快捷键"), this);
    hotkeyLabel->setObjectName(QStringLiteral("mutedLabel"));
    hotkeyRow->addWidget(hotkeyLabel);

    m_hotkeyEdit = new QKeySequenceEdit(this);
    m_hotkeyEdit->setObjectName(QStringLiteral("hotkeyEdit"));
    m_hotkeyEdit->setMaximumWidth(180);
    hotkeyRow->addWidget(m_hotkeyEdit);

    m_hotkeyResetButton = new QPushButton(QStringLiteral("恢复默认"), this);
    m_hotkeyResetButton->setObjectName(QStringLiteral("textButton"));
    m_hotkeyResetButton->setCursor(Qt::PointingHandCursor);
    hotkeyRow->addWidget(m_hotkeyResetButton);

    m_hotkeyDisableButton = new QPushButton(QStringLiteral("禁用"), this);
    m_hotkeyDisableButton->setObjectName(QStringLiteral("textButton"));
    m_hotkeyDisableButton->setCursor(Qt::PointingHandCursor);
    hotkeyRow->addWidget(m_hotkeyDisableButton);

    m_hotkeyLabel = new QLabel(this);
    m_hotkeyLabel->setObjectName(QStringLiteral("mutedLabel"));
    m_hotkeyLabel->setWordWrap(true);
    hotkeyRow->addWidget(m_hotkeyLabel, 1);

    rootLayout->addLayout(hotkeyRow);

    // ---------------------------------------------------------------- 状态行
    auto* statusRow = new QHBoxLayout();
    statusRow->setSpacing(10);

    m_statusLabel = new QLabel(QStringLiteral("就绪"), this);
    m_statusLabel->setObjectName(QStringLiteral("fileSearchStatus"));
    m_statusLabel->setWordWrap(true);
    statusRow->addWidget(m_statusLabel, 1);

    m_progress = new QProgressBar(this);
    m_progress->setRange(0, 0); // 不确定进度：目录规模未知
    m_progress->setTextVisible(false);
    m_progress->setMaximumWidth(150);
    m_progress->setMaximumHeight(6);
    m_progress->setVisible(false);
    statusRow->addWidget(m_progress);

    rootLayout->addLayout(statusRow);

    // ---------------------------------------------------------------- 结果区
    m_model = new FileSearchResultModel(this);

    m_view = new QTableView(this);
    m_view->setObjectName(QStringLiteral("fileSearchResults"));
    m_view->setModel(m_model);
    m_view->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_view->setSelectionMode(QAbstractItemView::SingleSelection);
    m_view->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_view->setShowGrid(false);
    m_view->setWordWrap(false);
    m_view->setTextElideMode(Qt::ElideMiddle);
    m_view->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_view->setContextMenuPolicy(Qt::CustomContextMenu);
    m_view->setMinimumHeight(120);
    m_view->verticalHeader()->setVisible(false);
    m_view->verticalHeader()->setDefaultSectionSize(26);

    QHeaderView* header = m_view->horizontalHeader();
    header->setHighlightSections(false);
    header->setStretchLastSection(true);
    header->setSectionResizeMode(FileSearchResultModel::NameColumn,
                                 QHeaderView::Interactive);
    header->setSectionResizeMode(FileSearchResultModel::TypeColumn,
                                 QHeaderView::Fixed);
    header->setSectionResizeMode(FileSearchResultModel::SizeColumn,
                                 QHeaderView::Fixed);
    header->setSectionResizeMode(FileSearchResultModel::ModifiedColumn,
                                 QHeaderView::Fixed);
    header->setSectionResizeMode(FileSearchResultModel::PathColumn,
                                 QHeaderView::Stretch);
    header->resizeSection(FileSearchResultModel::NameColumn, 260);
    header->resizeSection(FileSearchResultModel::TypeColumn, 100);
    header->resizeSection(FileSearchResultModel::SizeColumn, 90);
    header->resizeSection(FileSearchResultModel::ModifiedColumn, 140);

    rootLayout->addWidget(m_view, 1);

    m_emptyLabel = new QLabel(this);
    m_emptyLabel->setObjectName(QStringLiteral("emptyState"));
    m_emptyLabel->setAlignment(Qt::AlignCenter);
    m_emptyLabel->setWordWrap(true);
    rootLayout->addWidget(m_emptyLabel, 1);
}

void FileSearchPage::connectSignals()
{
    m_engine = new FileSearchEngine(this);

    connect(m_browseButton, &QPushButton::clicked, this, &FileSearchPage::browseScope);
    connect(m_recentButton, &QPushButton::clicked, this, &FileSearchPage::showRecentMenu);
    connect(m_searchButton, &QPushButton::clicked, this, &FileSearchPage::startSearch);
    connect(m_stopButton, &QPushButton::clicked, this, &FileSearchPage::stopSearch);
    connect(m_clearButton, &QPushButton::clicked, this, [this]() {
        clearResults();
        updateEmptyState();
    });
    connect(m_keywordEdit, &QLineEdit::returnPressed,
            this, &FileSearchPage::startSearch);

    connect(m_view, &QTableView::doubleClicked, this, [this](const QModelIndex&) {
        openCurrent();
    });
    connect(m_view, &QWidget::customContextMenuRequested,
            this, &FileSearchPage::showContextMenu);

    connect(m_engine, &FileSearchEngine::batchReady,
            this, &FileSearchPage::onBatchReady);
    connect(m_engine, &FileSearchEngine::progressChanged,
            this, &FileSearchPage::onProgressChanged);
    connect(m_engine, &FileSearchEngine::searchFinished,
            this, &FileSearchPage::onSearchFinished);

    connect(m_panelButton, &QPushButton::clicked, this, [this]() {
        if (m_host != nullptr) {
            // 先把当前条件交给插件，面板才会用同一份范围与排除项
            persistPreferences();
            m_host->showQuickPanel();
        }
    });

    // 勾选/下拉立即持久化：这类"默认偏好"改动不依赖是否发起搜索
    connect(m_hiddenCheck, &QCheckBox::toggled, this, [this]() { persistPreferences(); });
    connect(m_caseCheck, &QCheckBox::toggled, this, [this]() { persistPreferences(); });
    connect(m_typeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, [this](int) { persistPreferences(); });

    connect(m_hotkeyEdit, &QKeySequenceEdit::editingFinished,
            this, &FileSearchPage::applyHotkeyFromEdit);
    connect(m_hotkeyResetButton, &QPushButton::clicked, this, &FileSearchPage::resetHotkey);
    connect(m_hotkeyDisableButton, &QPushButton::clicked,
            this, &FileSearchPage::disableHotkey);
    m_hotkeyEdit->installEventFilter(this);
}

void FileSearchPage::loadPreferences()
{
    if (m_host == nullptr) {
        return;
    }

    const FileSearchPreferences prefs = m_host->preferences();

    const QSignalBlocker hiddenBlocker(m_hiddenCheck);
    const QSignalBlocker caseBlocker(m_caseCheck);
    const QSignalBlocker typeBlocker(m_typeCombo);
    const QSignalBlocker hotkeyBlocker(m_hotkeyEdit);

    QStringList roots = prefs.roots;
    if (roots.isEmpty()) {
        roots = QStringList{ QDir::homePath() };
    }
    m_scopeEdit->setText(QDir::toNativeSeparators(roots.join(kRootSeparator)));
    m_excludesEdit->setText(prefs.excludes.join(kRootSeparator));
    m_typeCombo->setCurrentIndex(qBound(0, prefs.typeFilter, 2));
    m_extensionsEdit->setText(prefs.extensions);
    m_hiddenCheck->setChecked(prefs.includeHidden);
    m_caseCheck->setChecked(prefs.matchCase);
    m_limitSpin->setValue(qBound(FileSearchPreferences::kMinResults,
                                 prefs.maxResults,
                                 FileSearchPreferences::kMaxResults));
    m_hotkeyEdit->setKeySequence(m_host->panelHotkey());

    const bool supported = m_host->hotkeySupported();
    m_hotkeyEdit->setEnabled(supported);
    m_hotkeyResetButton->setEnabled(supported);
    m_hotkeyDisableButton->setEnabled(supported);
    if (!supported) {
        const QString hint =
            QStringLiteral("当前会话不支持全局快捷键；可用「打开面板」手动唤起。");
        m_hotkeyEdit->setToolTip(hint);
        m_hotkeyResetButton->setToolTip(hint);
        m_hotkeyDisableButton->setToolTip(hint);
    }

    updateHotkeyLabel();
}

FileSearchPreferences FileSearchPage::collectPreferences() const
{
    FileSearchPreferences prefs;
    if (m_host != nullptr) {
        // 以插件中的 current 为基线，保留它维护的 recentRoots
        prefs = m_host->preferences();
    }

    prefs.roots = filesearch::splitPatterns(m_scopeEdit->text());
    prefs.excludes = filesearch::splitPatterns(m_excludesEdit->text());
    prefs.includeHidden = m_hiddenCheck->isChecked();
    prefs.matchCase = m_caseCheck->isChecked();
    prefs.typeFilter = m_typeCombo->currentIndex();
    prefs.extensions = m_extensionsEdit->text().trimmed();
    prefs.maxResults = m_limitSpin->value();
    return prefs;
}

void FileSearchPage::persistPreferences()
{
    if (m_host != nullptr) {
        m_host->setPreferences(collectPreferences());
    }
}

FileSearchQuery FileSearchPage::buildQuery(QStringList* invalidRoots) const
{
    const FileSearchPreferences prefs = collectPreferences();

    FileSearchQuery query;
    query.rootPaths = filesearch::existingDirectories(prefs.roots);
    if (invalidRoots != nullptr) {
        for (const QString& root : prefs.roots) {
            if (!query.rootPaths.contains(root)) {
                invalidRoots->append(root);
            }
        }
    }

    query.keyword = m_keywordEdit->text().trimmed();
    query.matchCase = prefs.matchCase;
    query.includeHidden = prefs.includeHidden;
    query.maxResults = prefs.maxResults;
    query.excludePatterns = prefs.excludes;

    switch (prefs.typeFilter) {
    case 1:
        query.includeFiles = true;
        query.includeDirs = false;
        break;
    case 2:
        query.includeFiles = false;
        query.includeDirs = true;
        break;
    default:
        query.includeFiles = true;
        query.includeDirs = true;
        break;
    }

    const QString extensions = prefs.extensions.trimmed();
    if (!extensions.isEmpty()) {
        query.extensions = filesearch::splitPatterns(extensions);
    }

    return query;
}

void FileSearchPage::browseScope()
{
    const QStringList current = filesearch::splitPatterns(m_scopeEdit->text());
    const QString start = current.isEmpty() ? QString() : current.first();

    const QString chosen = QFileDialog::getExistingDirectory(
        this,
        QStringLiteral("选择搜索范围"),
        QDir(start).exists() ? start : QDir::homePath());

    if (chosen.isEmpty()) {
        return;
    }

    // 已有其它范围时追加，便于一次搜多个目录；重复则只保留一份
    QStringList roots = current;
    const QString normalized = QDir::cleanPath(chosen);
    if (!roots.contains(normalized)) {
        roots.append(normalized);
    }

    m_scopeEdit->setText(QDir::toNativeSeparators(roots.join(kRootSeparator)));
}

void FileSearchPage::showRecentMenu()
{
    if (m_host == nullptr) {
        return;
    }

    const QStringList recent = m_host->preferences().recentRoots;

    QMenu menu(this);
    if (recent.isEmpty()) {
        QAction* empty = menu.addAction(QStringLiteral("（还没有历史范围）"));
        empty->setEnabled(false);
    } else {
        for (const QString& root : recent) {
            QAction* action = menu.addAction(QDir::toNativeSeparators(root));
            connect(action, &QAction::triggered, this, [this, root]() {
                m_scopeEdit->setText(QDir::toNativeSeparators(root));
            });
        }
        menu.addSeparator();
        QAction* clearAction = menu.addAction(QStringLiteral("清空历史"));
        connect(clearAction, &QAction::triggered, this, [this]() {
            if (m_host != nullptr) {
                m_host->clearRecentRoots();
            }
        });
    }

    menu.exec(m_recentButton->mapToGlobal(QPoint(0, m_recentButton->height())));
}

void FileSearchPage::startSearch()
{
    if (m_shutDown) {
        return;
    }

    QStringList invalidRoots;
    const FileSearchQuery query = buildQuery(&invalidRoots);

    m_invalidRootNotice.clear();
    if (!invalidRoots.isEmpty()) {
        m_invalidRootNotice =
            QStringLiteral("（已跳过不存在的范围：%1）")
                .arg(QDir::toNativeSeparators(invalidRoots.join(kRootSeparator)));
    }

    // 每次搜索都把当前条件落盘，同时让插件把新范围并入「最近」
    persistPreferences();

    clearResults();
    m_hasEverSearched = true;

    QString error;
    const quint64 id = m_engine->start(query, &error);
    if (id == 0) {
        m_activeId = 0;
        m_running = false;
        setRunning(false);
        setStatus(QStringLiteral("搜索失败：%1").arg(error));
        updateEmptyState();
        return;
    }

    m_activeId = id;
    m_running = true;
    setRunning(true);
    setStatus(QStringLiteral("正在扫描…"));
    updateEmptyState();
}

void FileSearchPage::stopSearch()
{
    if (!m_running) {
        return;
    }

    m_engine->cancel();
    setStatus(QStringLiteral("正在停止…"));
}

void FileSearchPage::onBatchReady(quint64 searchId, const QList<FileSearchHit>& hits)
{
    if (m_shutDown || searchId != m_activeId) {
        return; // 上一次检索的迟到批次：直接丢弃
    }

    m_model->appendHits(hits);
    updateEmptyState();
}

void FileSearchPage::onProgressChanged(quint64 searchId,
                                       int scanned,
                                       int matched,
                                       qint64 elapsedMs)
{
    if (m_shutDown || searchId != m_activeId || !m_running) {
        return;
    }

    setStatus(QStringLiteral("扫描 %1 项 · 命中 %2 项 · %3 秒 · %4")
                  .arg(filesearch_format::countText(scanned),
                       filesearch_format::countText(matched),
                       QString::number(elapsedMs / 1000.0, 'f', 1),
                       filesearch_format::rateText(scanned, elapsedMs)));
}

void FileSearchPage::onSearchFinished(quint64 searchId,
                                      bool canceled,
                                      bool truncated,
                                      int scanned,
                                      int matched,
                                      qint64 elapsedMs)
{
    if (m_shutDown || searchId != m_activeId) {
        return;
    }

    m_running = false;
    m_activeId = 0;
    setRunning(false);
    updateEmptyState();

    const QString base =
        QStringLiteral("扫描 %1 项 · 命中 %2 项 · %3 秒 · %4")
            .arg(filesearch_format::countText(scanned),
                 filesearch_format::countText(matched),
                 QString::number(elapsedMs / 1000.0, 'f', 2),
                 filesearch_format::rateText(scanned, elapsedMs));

    QString text;
    if (canceled) {
        text = QStringLiteral("已停止：%1").arg(base);
    } else if (truncated) {
        text = QStringLiteral("已达结果上限 %1 条：%2")
                   .arg(filesearch_format::countText(m_limitSpin->value()), base);
    } else {
        text = QStringLiteral("完成：%1").arg(base);
    }

    if (!m_invalidRootNotice.isEmpty()) {
        text += QLatin1Char(' ');
        text += m_invalidRootNotice;
    }
    setStatus(text);
    m_invalidRootNotice.clear();

    // 性能观测点：写进插件日志，便于事后回答"为什么这次这么慢"
    if (m_host != nullptr) {
        m_host->logSearchSummary(scanned, matched, elapsedMs);
    }
}

void FileSearchPage::setRunning(bool running)
{
    m_searchButton->setEnabled(!running);
    m_stopButton->setEnabled(running);
    m_progress->setVisible(running);

    // 运行中禁止改条件：否则"看到的进度"与"实际条件"不一致，容易误判
    m_scopeEdit->setEnabled(!running);
    m_browseButton->setEnabled(!running);
    m_recentButton->setEnabled(!running);
    m_typeCombo->setEnabled(!running);
    m_extensionsEdit->setEnabled(!running);
    m_excludesEdit->setEnabled(!running);
    m_hiddenCheck->setEnabled(!running);
    m_caseCheck->setEnabled(!running);
    m_limitSpin->setEnabled(!running);
}

void FileSearchPage::clearResults()
{
    m_model->clearResults();
    m_view->scrollToTop();
}

void FileSearchPage::updateEmptyState()
{
    const bool hasRows = (m_model->rowCount() > 0);

    m_view->setVisible(hasRows);
    m_emptyLabel->setVisible(!hasRows);

    if (hasRows) {
        return;
    }

    if (m_running) {
        m_emptyLabel->setText(QStringLiteral("正在扫描…"));
    } else if (m_hasEverSearched) {
        m_emptyLabel->setText(QStringLiteral(
            "没有匹配项。\n换个关键字、放宽类型/扩展名限制，或检查「排除」规则。"));
    } else {
        m_emptyLabel->setText(
            QStringLiteral("还没有结果。\n选择文件夹、输入关键字后点击「搜索」。"));
    }
}

void FileSearchPage::setStatus(const QString& text)
{
    m_statusLabel->setText(text);
}

void FileSearchPage::updateHotkeyLabel()
{
    if (m_hotkeyLabel == nullptr) {
        return;
    }

    if (m_host == nullptr) {
        m_hotkeyLabel->clear();
        return;
    }

    m_hotkeyLabel->setText(QStringLiteral("状态：%1").arg(m_host->hotkeyStatus()));
}

void FileSearchPage::applyHotkeyFromEdit()
{
    if (m_host == nullptr) {
        return;
    }

    QKeySequence sequence = m_hotkeyEdit->keySequence();
    if (sequence.count() > 1) {
        // 全局快捷键只接受单组组合键
        sequence = QKeySequence(sequence[0]);
        const QSignalBlocker blocker(m_hotkeyEdit);
        m_hotkeyEdit->setKeySequence(sequence);
    }

    // 录制结束：恢复注册并立即应用
    m_host->setHotkeySuspended(false);
    if (!m_host->setPanelHotkey(sequence)) {
        const QSignalBlocker blocker(m_hotkeyEdit);
        m_hotkeyEdit->setKeySequence(m_host->panelHotkey());
    }
    updateHotkeyLabel();
}

void FileSearchPage::resetHotkey()
{
    if (m_host == nullptr) {
        return;
    }

    const QKeySequence defaultKey(QStringLiteral("Ctrl+Alt+F"));
    {
        const QSignalBlocker blocker(m_hotkeyEdit);
        m_hotkeyEdit->setKeySequence(defaultKey);
    }
    m_host->setHotkeySuspended(false);
    m_host->setPanelHotkey(defaultKey);
    updateHotkeyLabel();
}

void FileSearchPage::disableHotkey()
{
    if (m_host == nullptr) {
        return;
    }

    {
        const QSignalBlocker blocker(m_hotkeyEdit);
        m_hotkeyEdit->setKeySequence(QKeySequence());
    }
    m_host->setHotkeySuspended(false);
    m_host->setPanelHotkey(QKeySequence());
    updateHotkeyLabel();
}

bool FileSearchPage::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == m_hotkeyEdit && m_host != nullptr) {
        if (event->type() == QEvent::FocusIn) {
            m_host->setHotkeySuspended(true);
            updateHotkeyLabel();
        } else if (event->type() == QEvent::FocusOut) {
            m_host->setHotkeySuspended(false);
            updateHotkeyLabel();
        }
    }

    return QWidget::eventFilter(watched, event);
}

int FileSearchPage::currentRow() const
{
    const QModelIndex index = m_view->currentIndex();
    return index.isValid() ? index.row() : -1;
}

void FileSearchPage::openCurrent()
{
    const FileSearchHit* hit = m_model->hitAt(currentRow());
    if (hit == nullptr) {
        return;
    }

    QDesktopServices::openUrl(QUrl::fromLocalFile(hit->path));
}

void FileSearchPage::revealCurrent()
{
    const FileSearchHit* hit = m_model->hitAt(currentRow());
    if (hit == nullptr) {
        return;
    }

    const QString path = hit->path;

#if defined(Q_OS_WIN)
    // explorer 要求 /select,<path> 作为同一个参数
    const QString argument = QStringLiteral("/select,") + QDir::toNativeSeparators(path);
    if (!QProcess::startDetached(QStringLiteral("explorer.exe"), { argument })) {
        QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(path).absolutePath()));
    }
#else
    QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(path).absolutePath()));
#endif
}

void FileSearchPage::copyCurrentPath()
{
    const FileSearchHit* hit = m_model->hitAt(currentRow());
    if (hit == nullptr) {
        return;
    }

    QGuiApplication::clipboard()->setText(QDir::toNativeSeparators(hit->path));
}

void FileSearchPage::showContextMenu(const QPoint& position)
{
    const QModelIndex index = m_view->indexAt(position);
    if (!index.isValid()) {
        return;
    }
    m_view->setCurrentIndex(index);

    QMenu menu(this);
    QAction* openAction = menu.addAction(QStringLiteral("打开"));
    QAction* revealAction = menu.addAction(QStringLiteral("打开所在文件夹"));
    menu.addSeparator();
    QAction* copyAction = menu.addAction(QStringLiteral("复制路径"));

    QAction* chosen = menu.exec(m_view->viewport()->mapToGlobal(position));
    if (chosen == openAction) {
        openCurrent();
    } else if (chosen == revealAction) {
        revealCurrent();
    } else if (chosen == copyAction) {
        copyCurrentPath();
    }
}

void FileSearchPage::detachHost()
{
    m_shutDown = true;

    if (m_engine != nullptr) {
        m_engine->cancelAndWait();
    }

    m_host = nullptr;
    m_searchButton->setEnabled(false);
    m_stopButton->setEnabled(false);
    m_panelButton->setEnabled(false);
    m_progress->setVisible(false);
    m_hotkeyEdit->setEnabled(false);
    m_hotkeyResetButton->setEnabled(false);
    m_hotkeyDisableButton->setEnabled(false);
    if (m_hotkeyLabel != nullptr) {
        m_hotkeyLabel->clear();
    }
    setStatus(QStringLiteral("插件已停用。"));
}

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
#include <QFileDialog>
#include <QFileInfo>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QProcess>
#include <QProgressBar>
#include <QPushButton>
#include <QRegularExpression>
#include <QSpinBox>
#include <QTableView>
#include <QUrl>
#include <QVBoxLayout>

FileSearchPage::FileSearchPage(FileSearchHost* host, QWidget* parent)
    : QWidget(parent)
    , m_host(host)
{
    buildUi();
    connectSignals();
    updateEmptyState();
}

void FileSearchPage::buildUi()
{
    setObjectName(QStringLiteral("fileSearchPage"));

    auto* rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(24, 20, 24, 20);
    rootLayout->setSpacing(12);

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
    m_scopeEdit->setPlaceholderText(QStringLiteral("选择要搜索的文件夹"));
    // 优先沿用面板/上一次使用的范围，没有则退回用户主目录
    const QString initialRoot = (m_host != nullptr && !m_host->searchRoot().isEmpty())
                                    ? m_host->searchRoot()
                                    : QDir::homePath();
    m_scopeEdit->setText(QDir::toNativeSeparators(initialRoot));
    scopeRow->addWidget(m_scopeEdit, 1);

    m_browseButton = new QPushButton(QStringLiteral("浏览…"), this);
    scopeRow->addWidget(m_browseButton);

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

    // ---------------------------------------------------------------- 选项行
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
    m_extensionsEdit->setMaximumWidth(180);
    filterRow->addWidget(m_extensionsEdit);

    m_hiddenCheck = new QCheckBox(QStringLiteral("包含隐藏项"), this);
    filterRow->addWidget(m_hiddenCheck);

    m_caseCheck = new QCheckBox(QStringLiteral("区分大小写"), this);
    filterRow->addWidget(m_caseCheck);

    auto* limitLabel = new QLabel(QStringLiteral("最多结果"), this);
    limitLabel->setObjectName(QStringLiteral("mutedLabel"));
    filterRow->addWidget(limitLabel);

    m_limitSpin = new QSpinBox(this);
    m_limitSpin->setRange(100, 50000);
    m_limitSpin->setSingleStep(1000);
    m_limitSpin->setValue(2000);
    m_limitSpin->setSuffix(QStringLiteral(" 条"));
    m_limitSpin->setMaximumWidth(120);
    filterRow->addWidget(m_limitSpin);

    filterRow->addStretch(1);
    rootLayout->addLayout(filterRow);

    // ---------------------------------------------------------------- 状态行
    auto* statusRow = new QHBoxLayout();
    statusRow->setSpacing(10);

    m_statusLabel = new QLabel(QStringLiteral("就绪"), this);
    m_statusLabel->setObjectName(QStringLiteral("fileSearchStatus"));
    m_statusLabel->setWordWrap(true);
    statusRow->addWidget(m_statusLabel, 1);

    m_hotkeyLabel = new QLabel(this);
    m_hotkeyLabel->setObjectName(QStringLiteral("mutedLabel"));
    m_hotkeyLabel->setWordWrap(true);
    statusRow->addWidget(m_hotkeyLabel);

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
            // 先把当前范围交给面板，避免面板用上一次的目录
            m_host->setSearchRoot(buildQuery().rootPath);
            m_host->showQuickPanel();
        }
    });

    updateHotkeyLabel();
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

    m_hotkeyLabel->setText(QStringLiteral("唤出快捷键：%1").arg(m_host->hotkeyStatus()));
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
    if (m_hotkeyLabel != nullptr) {
        m_hotkeyLabel->clear();
    }
    setStatus(QStringLiteral("插件已停用。"));
}

void FileSearchPage::browseScope()
{
    const QString start = QDir::fromNativeSeparators(m_scopeEdit->text().trimmed());
    const QString chosen = QFileDialog::getExistingDirectory(
        this,
        QStringLiteral("选择搜索范围"),
        QDir(start).exists() ? start : QDir::homePath());

    if (!chosen.isEmpty()) {
        m_scopeEdit->setText(QDir::toNativeSeparators(chosen));
    }
}

FileSearchQuery FileSearchPage::buildQuery() const
{
    FileSearchQuery query;

    const QString rawRoot = m_scopeEdit->text().trimmed();
    if (!rawRoot.isEmpty()) {
        query.rootPath = QDir::cleanPath(
            QDir(QDir::fromNativeSeparators(rawRoot)).absolutePath());
    }

    query.keyword = m_keywordEdit->text().trimmed();
    query.matchCase = m_caseCheck->isChecked();
    query.includeHidden = m_hiddenCheck->isChecked();
    query.maxResults = m_limitSpin->value();

    switch (m_typeCombo->currentIndex()) {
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

    const QString extensions = m_extensionsEdit->text().trimmed();
    if (!extensions.isEmpty()) {
        query.extensions = extensions.split(QRegularExpression(QStringLiteral("[;,\\s]+")),
                                           Qt::SkipEmptyParts);
    }

    return query;
}

void FileSearchPage::startSearch()
{
    if (m_shutDown) {
        return;
    }

    const FileSearchQuery query = buildQuery();

    clearResults();
    m_hasEverSearched = true;

    // 让快速面板沿用这次选择的范围
    if (m_host != nullptr && !query.rootPath.isEmpty()) {
        m_host->setSearchRoot(query.rootPath);
    }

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

    setStatus(QStringLiteral("扫描 %1 项 · 命中 %2 项 · %3 秒")
                  .arg(filesearch_format::countText(scanned),
                       filesearch_format::countText(matched),
                       QString::number(elapsedMs / 1000.0, 'f', 1)));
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

    const QString base = QStringLiteral("扫描 %1 项 · 命中 %2 项 · %3 秒")
                             .arg(filesearch_format::countText(scanned),
                                  filesearch_format::countText(matched),
                                  QString::number(elapsedMs / 1000.0, 'f', 1));

    if (canceled) {
        setStatus(QStringLiteral("已停止：%1").arg(base));
        return;
    }

    if (truncated) {
        setStatus(QStringLiteral("已达结果上限 %1 条：%2")
                      .arg(filesearch_format::countText(m_limitSpin->value()), base));
        return;
    }

    setStatus(QStringLiteral("完成：%1").arg(base));
}

void FileSearchPage::setRunning(bool running)
{
    m_searchButton->setEnabled(!running);
    m_stopButton->setEnabled(running);
    m_progress->setVisible(running);

    // 运行中禁止改条件：否则"看到的进度"与"实际条件"不一致，容易误判
    m_scopeEdit->setEnabled(!running);
    m_browseButton->setEnabled(!running);
    m_typeCombo->setEnabled(!running);
    m_extensionsEdit->setEnabled(!running);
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
        m_emptyLabel->setText(QStringLiteral("没有匹配项。\n换个关键字、放宽类型/扩展名限制，或勾选「包含隐藏项」。"));
    } else {
        m_emptyLabel->setText(
            QStringLiteral("还没有结果。\n选择文件夹、输入关键字后点击「搜索」。"));
    }
}

void FileSearchPage::setStatus(const QString& text)
{
    m_statusLabel->setText(text);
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

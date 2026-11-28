#ifndef LITETOOLS_FILESEARCH_PAGE_H
#define LITETOOLS_FILESEARCH_PAGE_H

#include <QWidget>

#include "filesearch_preferences.h"
#include "filesearch_types.h"

class QCheckBox;
class QComboBox;
class QEvent;
class QKeySequenceEdit;
class QLabel;
class QLineEdit;
class QProgressBar;
class QPushButton;
class QSpinBox;
class QTableView;

class FileSearchEngine;
class FileSearchHost;
class FileSearchResultModel;

/*!
    \brief 文件搜索页面。

    交互：

      · 搜索范围可写多个文件夹（`;` 分隔），也可从「最近」里挑；
      · 关键字支持子串与 `* ?` 通配符；排除项按名称过滤整棵子树；
      · 结果实时流入表格，可随时「停止」；双击打开，右键定位/复制路径；
      · 设置（范围、排除、过滤、上限、快捷键）随插件持久化，「最近」自动累积。

    工程取舍：

      · 不建索引：直接遍历目录树，换来"零后台占用、无需等待索引"；
      · 重活全在独立线程，UI 始终可响应；
      · 页面只经 FileSearchHost 与插件交互，不直接依赖插件实现。
*/
class FileSearchPage : public QWidget
{
    Q_OBJECT

public:
    explicit FileSearchPage(FileSearchHost* host, QWidget* parent = nullptr);

    /*!
        \brief 插件 shutdown 时调用：终止检索并断开 UI 回调。

        页面控件可能比插件对象晚一步销毁，之后不得再触发宿主侧行为。
    */
    void detachHost();

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private slots:
    void browseScope();
    void showRecentMenu();
    void startSearch();
    void stopSearch();

    void onBatchReady(quint64 searchId, const QList<FileSearchHit>& hits);
    void onProgressChanged(quint64 searchId, int scanned, int matched, qint64 elapsedMs);
    void onSearchFinished(quint64 searchId,
                          bool canceled,
                          bool truncated,
                          int scanned,
                          int matched,
                          qint64 elapsedMs);

    void openCurrent();
    void revealCurrent();
    void copyCurrentPath();
    void showContextMenu(const QPoint& position);

    void applyHotkeyFromEdit();
    void resetHotkey();
    void disableHotkey();

private:
    void buildUi();
    void connectSignals();

    void loadPreferences();
    void persistPreferences();
    FileSearchPreferences collectPreferences() const;
    FileSearchQuery buildQuery(QStringList* invalidRoots = nullptr) const;

    void setRunning(bool running);
    void clearResults();
    void updateEmptyState();
    void updateHotkeyLabel();
    void setStatus(const QString& text);
    int currentRow() const;

    FileSearchEngine* m_engine = nullptr;
    FileSearchResultModel* m_model = nullptr;
    FileSearchHost* m_host = nullptr;

    QLineEdit* m_scopeEdit = nullptr;
    QPushButton* m_browseButton = nullptr;
    QPushButton* m_recentButton = nullptr;
    QLineEdit* m_keywordEdit = nullptr;
    QPushButton* m_searchButton = nullptr;
    QPushButton* m_stopButton = nullptr;
    QPushButton* m_clearButton = nullptr;
    QPushButton* m_panelButton = nullptr;
    QComboBox* m_typeCombo = nullptr;
    QLineEdit* m_extensionsEdit = nullptr;
    QLineEdit* m_excludesEdit = nullptr;
    QCheckBox* m_hiddenCheck = nullptr;
    QCheckBox* m_caseCheck = nullptr;
    QSpinBox* m_limitSpin = nullptr;
    QKeySequenceEdit* m_hotkeyEdit = nullptr;
    QPushButton* m_hotkeyResetButton = nullptr;
    QPushButton* m_hotkeyDisableButton = nullptr;
    QLabel* m_hotkeyLabel = nullptr;
    QTableView* m_view = nullptr;
    QLabel* m_emptyLabel = nullptr;
    QLabel* m_statusLabel = nullptr;
    QProgressBar* m_progress = nullptr;

    quint64 m_activeId = 0;
    bool m_running = false;
    bool m_hasEverSearched = false;
    bool m_shutDown = false;

    //! 本次搜索跳过的无效范围，收尾时并入状态文本
    QString m_invalidRootNotice;
};

#endif // LITETOOLS_FILESEARCH_PAGE_H

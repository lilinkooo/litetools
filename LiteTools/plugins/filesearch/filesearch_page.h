#ifndef LITETOOLS_FILESEARCH_PAGE_H
#define LITETOOLS_FILESEARCH_PAGE_H

#include <QWidget>

#include "filesearch_types.h"

class QCheckBox;
class QComboBox;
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
    \brief 文件搜索页面（阶段 1：宿主页面内完成搜索；阶段 2 增加面板入口）。

    交互：

      · 上方选择搜索范围（任意文件夹）；
      · 输入关键字（子串匹配，支持 * ? 通配符）后回车或点「搜索」；
      · 结果实时流入表格，可随时按「停止」终止；
      · 双击打开，右键可打开所在文件夹或复制路径；
      · 「打开面板」在不支持全局快捷键的会话里也能唤起快速面板。

    工程取舍：

      · 不建索引：直接遍历目录树。首次搜索结果随目录规模线性增长，
        但换来"零后台占用、无需等待索引"；
      · 结果上限由用户指定，达到上限主动停止，避免内存失控；
      · 搜索在独立线程，UI 始终可响应，停止是"下一个检查点即退出"。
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

private slots:
    void browseScope();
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

private:
    void buildUi();
    void connectSignals();
    void updateHotkeyLabel();

    FileSearchQuery buildQuery() const;
    void setRunning(bool running);
    void clearResults();
    void updateEmptyState();
    void setStatus(const QString& text);

    int currentRow() const;

    FileSearchEngine* m_engine = nullptr;
    FileSearchResultModel* m_model = nullptr;
    FileSearchHost* m_host = nullptr;

    QLineEdit* m_scopeEdit = nullptr;
    QPushButton* m_browseButton = nullptr;
    QLineEdit* m_keywordEdit = nullptr;
    QPushButton* m_searchButton = nullptr;
    QPushButton* m_stopButton = nullptr;
    QPushButton* m_clearButton = nullptr;
    QPushButton* m_panelButton = nullptr;
    QComboBox* m_typeCombo = nullptr;
    QLineEdit* m_extensionsEdit = nullptr;
    QCheckBox* m_hiddenCheck = nullptr;
    QCheckBox* m_caseCheck = nullptr;
    QSpinBox* m_limitSpin = nullptr;
    QTableView* m_view = nullptr;
    QLabel* m_emptyLabel = nullptr;
    QLabel* m_statusLabel = nullptr;
    QLabel* m_hotkeyLabel = nullptr;
    QProgressBar* m_progress = nullptr;

    quint64 m_activeId = 0;
    bool m_running = false;
    bool m_hasEverSearched = false;
    bool m_shutDown = false;
};

#endif // LITETOOLS_FILESEARCH_PAGE_H

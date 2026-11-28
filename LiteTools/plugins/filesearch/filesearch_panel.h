#ifndef LITETOOLS_FILESEARCH_PANEL_H
#define LITETOOLS_FILESEARCH_PANEL_H

#include <QWidget>

#include "filesearch_types.h"

class QLabel;
class QLineEdit;
class QTableView;
class QTimer;

class FileSearchEngine;
class FileSearchHost;
class FileSearchResultModel;

/*!
    \brief 光标处弹出的文件搜索面板（阶段 2）。

    交互对齐"随手搜一个文件"的场景：

      · 全局快捷键（默认 Ctrl+Alt+F）在光标附近弹出；
      · 输入即搜（250ms 防抖），结果流式填入；
      · ↑/↓ 选择，Enter 打开，Ctrl+Enter 打开所在文件夹；
      · Esc、点击面板外或再次按快捷键关闭；
      · 顶部标题条按住可拖动（无边框弹窗没有系统标题栏）。

    搜索范围、排除项与隐藏项取自 FileSearchHost::preferences()，
    与「文件搜索」页共用同一份设置。
    面板自带一个 FileSearchEngine，与页面互不干扰。
*/
class FileSearchPanel : public QWidget
{
    Q_OBJECT

public:
    explicit FileSearchPanel(FileSearchHost* host, QWidget* parent = nullptr);
    ~FileSearchPanel() override;

    //! 在全局坐标附近弹出（自动避开屏幕边缘）
    void popupAt(const QPoint& globalPosition);

    //! 插件 shutdown/停用时调用：终止检索、断开宿主
    void shutdown();

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void buildUi();
    void startSearch();
    void openCurrent();
    void revealCurrent();
    void moveSelection(int delta);
    void updateStatus();
    void updateEmptyState();
    const FileSearchHit* currentHit() const;

    void onBatchReady(quint64 searchId, const QList<FileSearchHit>& hits);
    void onProgressChanged(quint64 searchId, int scanned, int matched, qint64 elapsedMs);
    void onSearchFinished(quint64 searchId,
                          bool canceled,
                          bool truncated,
                          int scanned,
                          int matched,
                          qint64 elapsedMs);

    FileSearchHost* m_host = nullptr;
    FileSearchEngine* m_engine = nullptr;
    FileSearchResultModel* m_model = nullptr;

    QLineEdit* m_searchEdit = nullptr;
    QTableView* m_view = nullptr;
    QLabel* m_emptyLabel = nullptr;
    QLabel* m_statusLabel = nullptr;
    QLabel* m_dragBar = nullptr;
    QTimer* m_debounce = nullptr;

    //! 拖动标题条时用来计算窗口新位置
    bool m_dragging = false;
    QPoint m_dragOffset;

    quint64 m_activeId = 0;
    bool m_running = false;
    bool m_shutDown = false;
};

#endif // LITETOOLS_FILESEARCH_PANEL_H

#ifndef LITETOOLS_CLIPBOARD_PAGE_H
#define LITETOOLS_CLIPBOARD_PAGE_H

#include <QWidget>

#include "clipboard_page_host.h"

class QCheckBox;
class QEvent;
class QKeySequenceEdit;
class QLabel;
class QLineEdit;
class QListWidget;
class QSpinBox;
class QTimer;

/*!
    \brief 剪贴板历史页面。

    UI 只做展示与转发：数据查询、写剪贴板、持久化设置全部由 ClipboardPageHost
    （插件）完成。列表用 QListWidget：当前数据量（默认上限 500）下足够，
    也避免过早引入自定义 model/delegate。

    全局快捷键唤起的快速面板（clipboard_panel）复用同一个 Host 接口。
*/
class ClipboardPage : public QWidget
{
    Q_OBJECT

public:
    explicit ClipboardPage(ClipboardPageHost* host, QWidget* parent = nullptr);

    /*!
        \brief 插件 shutdown 时调用：断开与插件的连接。

        页面控件可能比插件对象晚一步销毁（deleteLater），期间仍可能收到
        FocusOut 等事件；detach 之后页面不再回调宿主。
    */
    void detachHost();

public slots:
    void refresh();

protected:
    void showEvent(QShowEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void copyCurrent();
    void togglePinCurrent();
    void deleteCurrent();
    void showContextMenu(const QPoint& position);
    void updateHotkeyStatus();
    qint64 currentEntryId() const;

    ClipboardPageHost* m_host = nullptr;
    QLineEdit* m_searchEdit = nullptr;
    QListWidget* m_list = nullptr;
    QLabel* m_emptyLabel = nullptr;
    QSpinBox* m_maxItemsSpin = nullptr;
    QCheckBox* m_ignoreDuplicatesCheck = nullptr;
    QCheckBox* m_monitoringCheck = nullptr;
    QKeySequenceEdit* m_hotkeyEdit = nullptr;
    QLabel* m_hotkeyStatusLabel = nullptr;
    QTimer* m_searchTimer = nullptr;
};

#endif // LITETOOLS_CLIPBOARD_PAGE_H

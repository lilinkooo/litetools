#ifndef LITETOOLS_CLIPBOARD_PAGE_H
#define LITETOOLS_CLIPBOARD_PAGE_H

#include <QWidget>

#include "clipboard_page_host.h"

class QCheckBox;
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

public slots:
    void refresh();

protected:
    void showEvent(QShowEvent* event) override;

private:
    void copyCurrent();
    void togglePinCurrent();
    void deleteCurrent();
    void showContextMenu(const QPoint& position);
    qint64 currentEntryId() const;

    ClipboardPageHost* m_host = nullptr;
    QLineEdit* m_searchEdit = nullptr;
    QListWidget* m_list = nullptr;
    QLabel* m_emptyLabel = nullptr;
    QSpinBox* m_maxItemsSpin = nullptr;
    QCheckBox* m_ignoreDuplicatesCheck = nullptr;
    QCheckBox* m_monitoringCheck = nullptr;
    QTimer* m_searchTimer = nullptr;
};

#endif // LITETOOLS_CLIPBOARD_PAGE_H

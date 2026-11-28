#ifndef LITETOOLS_CLIPBOARD_PAGE_H
#define LITETOOLS_CLIPBOARD_PAGE_H

#include <QWidget>

#include "clipboard_repository.h"

class QCheckBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QSpinBox;
class QTimer;

/*!
    \brief 页面访问插件能力的接口（由插件实现）。

    页面不直接依赖插件类：它只知道自己需要"查列表 / 复制 / 置顶 / 删除 / 设置"。
    这样页面可以独立测试，也避免页面与插件头文件互相包含。
*/
class ClipboardPageHost
{
public:
    virtual ~ClipboardPageHost() = default;

    virtual QList<ClipboardEntry> entries(const QString& search) const = 0;
    virtual void copyEntry(qint64 id) = 0;
    virtual void setPinned(qint64 id, bool pinned) = 0;
    virtual void removeEntry(qint64 id) = 0;
    virtual void clearAll() = 0;

    virtual int maxItems() const = 0;
    virtual void setMaxItems(int value) = 0;
    virtual bool ignoreDuplicates() const = 0;
    virtual void setIgnoreDuplicates(bool ignore) = 0;
    virtual bool monitoring() const = 0;
    virtual void setMonitoring(bool enabled) = 0;
};

/*!
    \brief 剪贴板历史页面。

    UI 只做展示与转发：数据查询、写剪贴板、持久化设置全部由 ClipboardPageHost
    （插件）完成。列表用 QListWidget：当前数据量（默认上限 500）下足够，
    也避免过早引入自定义 model/delegate。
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

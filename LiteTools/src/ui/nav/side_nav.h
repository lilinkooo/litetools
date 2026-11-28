#ifndef LITETOOLS_UI_SIDE_NAV_H
#define LITETOOLS_UI_SIDE_NAV_H

#include <QHash>
#include <QString>
#include <QWidget>

class QAbstractButton;
class QVBoxLayout;

namespace litetools {

class PageRegistry;
class ThemeManager;

/*!
    \brief 左侧导航：按 PageRegistry 的页面列表动态构建。

    只负责"选中并通知"：真正的页面创建与切换由 MainWindow 完成，
    因此导航不持有页面控件，也不承担懒加载逻辑。

    插件页面变化（注册/注销）时 MainWindow 调用 rebuild()；
    当前选中项在重建后按 pageId 恢复。
*/
class SideNav : public QWidget
{
    Q_OBJECT

public:
    SideNav(PageRegistry* registry, ThemeManager* theme, QWidget* parent = nullptr);

    void setCurrentPage(const QString& pageId);

public slots:
    void rebuild();

signals:
    void pageActivated(const QString& pageId);

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    PageRegistry* m_registry = nullptr;
    ThemeManager* m_theme = nullptr;
    QVBoxLayout* m_layout = nullptr;
    QHash<QString, QAbstractButton*> m_items;
    QString m_currentPageId;
};

} // namespace litetools

#endif // LITETOOLS_UI_SIDE_NAV_H

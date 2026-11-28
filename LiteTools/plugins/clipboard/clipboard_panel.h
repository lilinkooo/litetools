#ifndef LITETOOLS_CLIPBOARD_PANEL_H
#define LITETOOLS_CLIPBOARD_PANEL_H

#include <QWidget>

#include "clipboard_repository.h"

class QLabel;
class QLineEdit;
class QListWidget;
class QTimer;
class ClipboardPageHost;

/*!
    \brief 光标处弹出的剪贴板快速面板。

    交互对齐系统剪贴板（Win+V 风格）：

      · Ctrl+Alt+V 在光标附近弹出，输入即搜索；
      · ↑/↓ 选择，Enter 粘贴回唤起前的窗口；
      · Ctrl+Enter 只复制、Del 删除、Ctrl+P 置顶；
      · Esc、点击面板外或再次按快捷键关闭；
      · 顶部标题条按住可拖动，拖走后不会被下次唤起重置位置以外的影响
        （下次唤起仍按光标定位重新摆放）。

    面板只做展示与按键转发：数据来自 ClipboardPageHost，
    "把内容送进目标窗口"由插件完成（面板不碰全局输入注入）。
*/
class ClipboardPanel : public QWidget
{
    Q_OBJECT

public:
    ClipboardPanel(ClipboardPageHost* host, bool pasteSupported, QWidget* parent = nullptr);

    //! 在全局坐标附近弹出（自动避开屏幕边缘）
    void popupAt(const QPoint& globalPosition);

    //! 重新查询并刷新列表；尽量保持原选中项
    void refresh();

    //! 从页面手动打开时没有"目标窗口"，切换为仅复制模式
    void setPasteSupported(bool supported);

signals:
    //! paste=false 表示用户只要求复制（Ctrl+Enter 或平台不支持粘贴）
    void entryAccepted(qint64 id, bool paste);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void acceptCurrent(bool paste);
    void deleteCurrent();
    void togglePinCurrent();
    void moveSelection(int delta);
    void updateHint();
    qint64 currentEntryId() const;

    ClipboardPageHost* m_host = nullptr;
    bool m_pasteSupported = false;
    QLabel* m_dragBar = nullptr;
    QLineEdit* m_searchEdit = nullptr;
    QListWidget* m_list = nullptr;
    QLabel* m_emptyLabel = nullptr;
    QLabel* m_hintLabel = nullptr;
    QTimer* m_searchTimer = nullptr;

    //! 拖动标题条时用来计算窗口新位置
    bool m_dragging = false;
    QPoint m_dragOffset;
};

#endif // LITETOOLS_CLIPBOARD_PANEL_H

# ============================================================================
# clipboard —— 剪贴板历史插件
#
# 首个真实工具插件：IBackgroundService（监听剪贴板）+ IPageProvider（历史页）。
# 只依赖 Qt 与 src/pluginsdk，不链接宿主库。
# ============================================================================

QT += core gui widgets

TEMPLATE = lib
CONFIG  += plugin

# 必须在引用 BIN_DIR 之前 include
include(../../common.pri)
include(../../src/pluginsdk/pluginsdk.pri)

TARGET  = clipboard
DESTDIR = $$BIN_DIR/plugins

INCLUDEPATH += $$PWD

HEADERS += \
    clipboard_page.h \
    clipboard_page_host.h \
    clipboard_panel.h \
    clipboard_plugin.h \
    clipboard_repository.h \
    clipboard_text.h

SOURCES += \
    clipboard_page.cpp \
    clipboard_panel.cpp \
    clipboard_plugin.cpp \
    clipboard_repository.cpp

# metadata.json 同时供 moc（静态元数据）与 qrc（运行期 metadata()）使用
RESOURCES += clipboard.qrc
DISTFILES += metadata.json

win32 {
    # 快速面板用 AttachThreadInput / SetForegroundWindow 兜底前台激活
    LIBS += -luser32
}

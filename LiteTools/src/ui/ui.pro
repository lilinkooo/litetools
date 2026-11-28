# ============================================================================
# litetools_ui —— 主窗口、导航与自绘控件（静态库）
#
# 依赖 core：使用 PageRegistry（页面登记）与 ThemeManager（令牌）。
# 不依赖 Application：窗口只认"数据与主题"，由 main 负责装配。
# ============================================================================

QT += core gui widgets

TEMPLATE = lib
CONFIG  += staticlib

# 必须在引用 BIN_DIR 之前 include
include(../../common.pri)
include(../../src/pluginsdk/pluginsdk.pri)

TARGET  = litetools_ui
DESTDIR = $$BIN_DIR

INCLUDEPATH += \
    $$PWD \
    $$PWD/../core

HEADERS += \
    main_window.h \
    page_ids.h \
    nav/side_nav.h \
    pages/plugin_management_page.h \
    pages/settings_page.h \
    tray/system_tray.h \
    widgets/icon_button.h \
    widgets/switch_button.h \
    widgets/toast.h \
    window/resize_grip.h \
    window/title_bar.h

SOURCES += \
    main_window.cpp \
    nav/side_nav.cpp \
    pages/plugin_management_page.cpp \
    pages/settings_page.cpp \
    tray/system_tray.cpp \
    widgets/icon_button.cpp \
    widgets/switch_button.cpp \
    widgets/toast.cpp \
    window/resize_grip.cpp \
    window/title_bar.cpp

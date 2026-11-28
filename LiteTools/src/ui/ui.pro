# ============================================================================
# litetools_ui —— 窗口与自绘控件（静态库）
#
# 步骤 2 只有 MainWindow 占位；步骤 8/9 加入主题、无边框窗口、导航与控件库。
# 依赖：core（步骤 8 起使用 ThemeManager / IconService）
# ============================================================================

QT += core gui widgets

TEMPLATE = lib
CONFIG  += staticlib

# 必须在引用 BIN_DIR 之前 include：BIN_DIR 在 common.pri 中定义
include(../../common.pri)

TARGET  = litetools_ui
DESTDIR = $$BIN_DIR

INCLUDEPATH += $$PWD

HEADERS += \
    main_window.h

SOURCES += \
    main_window.cpp

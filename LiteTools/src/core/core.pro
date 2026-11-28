# ============================================================================
# litetools_core —— 宿主服务实现（静态库）
#
# 这一步（步骤 2）只有 Application 与版本信息；
# 步骤 3 起加入 paths / config / db / log，步骤 5 起加入 plugin。
#
# 约束：core 不得依赖 ui（窗口属于 ui 层），也不得包含任何插件实现。
# ============================================================================

QT += core gui widgets

TEMPLATE = lib
CONFIG  += staticlib

# 必须在引用 BIN_DIR 之前 include：BIN_DIR 在 common.pri 中定义
include(../../common.pri)

TARGET  = litetools_core
DESTDIR = $$BIN_DIR

INCLUDEPATH += $$PWD

HEADERS += \
    version.h \
    app/application.h

SOURCES += \
    app/application.cpp

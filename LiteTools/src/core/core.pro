# ============================================================================
# litetools_core —— 宿主服务实现（静态库）
#
# 本步骤（步骤 3）包含：
#   paths/    运行目录（XDG / %APPDATA%）
#   log/      spdlog 日志 + Qt 消息桥接
#   db/       SQLite 连接封装与版本化迁移
#   config/   SettingsStore（SQLite + 内存缓存）
#   app/      启动编排、命令行、单实例
#
# 约束：core 不得依赖 ui（窗口属于 ui 层），也不得包含任何插件实现。
# ============================================================================

QT += core gui widgets sql network

TEMPLATE = lib
CONFIG  += staticlib

# 必须在引用 BIN_DIR 之前 include：BIN_DIR / LT_DEPS_DIR 在 common.pri 中定义
include(../../common.pri)
include(../../src/pluginsdk/pluginsdk.pri)

TARGET  = litetools_core
DESTDIR = $$BIN_DIR

INCLUDEPATH += $$PWD
INCLUDEPATH += $$LT_DEPS_DIR/spdlog/include

# 不要自己定义 SPDLOG_HEADER_ONLY：spdlog 的 common.h 在未定义
# SPDLOG_COMPILED_LIB 时已经定义了它，重复定义会触发 C4005 宏重定义警告。

HEADERS += \
    version.h \
    app/application.h \
    app/command_line.h \
    app/single_instance.h \
    config/settings_store.h \
    db/database.h \
    db/migrations.h \
    event/event_bus.h \
    log/logger.h \
    paths/app_paths.h \
    platform/global_shortcut.h \
    platform/input_injector.h \
    platform/session.h \
    platform/x11_runtime.h \
    plugin/host_context.h \
    plugin/page_registry.h \
    plugin/plugin_manager.h \
    plugin/plugin_state_store.h \
    theme/theme_manager.h \
    theme/theme_tokens.h

SOURCES += \
    app/application.cpp \
    app/command_line.cpp \
    app/single_instance.cpp \
    config/settings_store.cpp \
    db/database.cpp \
    db/migrations.cpp \
    event/event_bus.cpp \
    log/logger.cpp \
    paths/app_paths.cpp \
    platform/global_shortcut.cpp \
    platform/input_injector.cpp \
    platform/x11_runtime.cpp \
    plugin/host_context.cpp \
    plugin/page_registry.cpp \
    plugin/plugin_manager.cpp \
    plugin/plugin_state_store.cpp \
    theme/theme_manager.cpp \
    theme/theme_tokens.cpp

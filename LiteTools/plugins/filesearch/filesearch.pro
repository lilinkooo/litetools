# ============================================================================
# filesearch —— 文件搜索插件（阶段 1：页面 + 检索核心）
#
# 不建索引：直接在独立线程遍历目录树，结果批量回传，可随时终止。
# 只依赖 Qt 与 src/pluginsdk，不链接宿主任何库。
# ============================================================================

QT += core gui widgets

TEMPLATE = lib
CONFIG  += plugin

# 必须在引用 BIN_DIR 之前 include：BIN_DIR 在 common.pri 中定义
include(../../common.pri)
include(../../src/pluginsdk/pluginsdk.pri)

TARGET  = filesearch
DESTDIR = $$BIN_DIR/plugins

INCLUDEPATH += $$PWD

HEADERS += \
    filesearch_engine.h \
    filesearch_format.h \
    filesearch_model.h \
    filesearch_page.h \
    filesearch_plugin.h \
    filesearch_task.h \
    filesearch_types.h

SOURCES += \
    filesearch_engine.cpp \
    filesearch_model.cpp \
    filesearch_page.cpp \
    filesearch_plugin.cpp \
    filesearch_task.cpp

# metadata.json 同时供 moc（静态元数据）与 qrc（运行期 metadata()）使用
RESOURCES += filesearch.qrc
DISTFILES += metadata.json

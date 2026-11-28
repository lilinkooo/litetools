# ============================================================================
# hello —— 插件契约的最小示例
#
# 只依赖 Qt 与 src/pluginsdk（header-only），不链接宿主任何库。
# 产物：<repo>/LiteTools_x64/plugins/hello.dll（Linux: libhello.so）
#
# 步骤 5 接入加载器后，宿主才会真正发现并加载它。
# ============================================================================

QT += core gui widgets

TEMPLATE = lib
CONFIG  += plugin

# 必须在引用 BIN_DIR 之前 include：BIN_DIR 在 common.pri 中定义
include(../../common.pri)
include(../../src/pluginsdk/pluginsdk.pri)

TARGET  = hello
DESTDIR = $$BIN_DIR/plugins

INCLUDEPATH += $$PWD

HEADERS += hello_plugin.h
SOURCES += hello_plugin.cpp

# metadata.json 同时被两处使用：
#   · Q_PLUGIN_METADATA(FILE ...) 由 moc 嵌入静态元数据；
#   · hello.qrc 编进资源，供 metadata() 读取，保证只有一份真来源。
RESOURCES += hello.qrc
DISTFILES += metadata.json

# ============================================================================
# LiteTools 顶层工程
#
# 模块与依赖（构建顺序即依赖顺序）：
#   src/core   宿主服务实现        静态库 litetools_core
#   src/ui     窗口与自绘控件      静态库 litetools_ui（依赖 core）
#   src/app    可执行程序          只做装配与启动（依赖 core、ui）
#   plugins    插件子工程集合      动态库（只依赖 Qt + src/pluginsdk）
# ============================================================================

TEMPLATE = subdirs
CONFIG  += ordered

SUBDIRS += core ui app plugins

core.subdir    = src/core
ui.subdir      = src/ui
app.subdir     = src/app
plugins.subdir = plugins

ui.depends  = core
app.depends = core ui

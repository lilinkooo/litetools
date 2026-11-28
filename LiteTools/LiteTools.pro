# ============================================================================
# LiteTools 顶层工程
#
# 模块与依赖（构建顺序即依赖顺序）：
#   src/core   宿主服务实现        静态库 litetools_core
#   src/ui     窗口与自绘控件      静态库 litetools_ui（依赖 core）
#   src/app    可执行程序          只做装配与启动（依赖 core、ui）
#
# 插件工程在步骤 6 接入：届时新增 plugins/plugins.pro 并把 plugins 加进 SUBDIRS。
# 约定与理由见 docs/03-目录结构与命名约定.md、docs/adr/0001-tech-stack.md。
# ============================================================================

TEMPLATE = subdirs
CONFIG  += ordered

SUBDIRS += core ui app

core.subdir = src/core
ui.subdir   = src/ui
app.subdir  = src/app

ui.depends  = core
app.depends = core ui

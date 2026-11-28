# ============================================================================
# LiteTools 可执行程序
#
# 本模块只做装配：创建 Application、创建主窗口、进入事件循环。
# 任何业务初始化都应放进 core（Application 或对应服务），不要写在这里。
# ============================================================================

QT += core gui widgets sql network

TEMPLATE = app
TARGET   = LiteTools

# 必须在引用 BIN_DIR 之前 include：BIN_DIR 在 common.pri 中定义
include(../../common.pri)
include(../../src/pluginsdk/pluginsdk.pri)

DESTDIR = $$BIN_DIR

INCLUDEPATH += \
    $$PWD/../core \
    $$PWD/../ui

SOURCES += main.cpp

# 资源编译进可执行文件（静态库里的 qrc 需要额外初始化，放这里最省事）
RESOURCES += ../../resources/resources.qrc

# ---------------------------------------------------------------------------
# 链接同仓库静态库
#
# 直接写文件路径而不是 -l：Windows 上 qmake 的静态库命名为 <target>.lib，
# Linux 为 lib<target>.a，用 -l 需要各平台分别处理前缀，直接给路径更稳。
# ---------------------------------------------------------------------------
win32 {
    LIBS += $$BIN_DIR/litetools_ui.lib $$BIN_DIR/litetools_core.lib
    PRE_TARGETDEPS += $$BIN_DIR/litetools_core.lib $$BIN_DIR/litetools_ui.lib

    # ui 里的无边框窗口用到 Win32 API（MonitorFromWindow / GetMonitorInfoW），
    # 二者在 user32 中；静态库本身不做链接，必须由最终 exe 声明。
    LIBS += -luser32
} else {
    LIBS += -L$$BIN_DIR -llitetools_ui -llitetools_core
    PRE_TARGETDEPS += $$BIN_DIR/liblitetools_core.a $$BIN_DIR/liblitetools_ui.a
}

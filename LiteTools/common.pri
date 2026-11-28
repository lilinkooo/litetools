# ============================================================================
# 全局构建约定：每个子工程都 include 本文件。
# 只放"所有模块都必须一致"的东西；模块私有配置留在各自的 .pro 里。
# ============================================================================

CONFIG += c++17
DEFINES += QT_DEPRECATED_WARNINGS

# 产物统一到仓库根的 LiteTools_x64/（与既有工程约定一致）。
# 本文件位于 <repo>/LiteTools/common.pri，故上一级的 LiteTools_x64/ 即仓库根产物目录。
BIN_DIR = $$clean_path($$PWD/../LiteTools_x64)

# 第三方依赖根目录（spdlog 等），与工程目录同级、位于仓库根。
# 依赖不入库（.gitignore 已忽略 dependence/），获取方式见 docs/04。
LT_DEPS_DIR = $$clean_path($$PWD/../dependence)

# 单一配置构建。
# Windows 上 qmake 默认 debug_and_release=true，会生成 Makefile.Debug 与
# Makefile.Release 并共用同一个 DESTDIR_TARGET；一旦 Debug/Release 混链，
# 会出现"静态库与 exe 运行库不一致"的链接/运行期问题。这里关闭之，
# 由构建脚本显式传 CONFIG+=release 或 CONFIG+=debug 决定唯一配置。
CONFIG -= debug_and_release debug_and_release_target

# 未显式指定时默认 Release
CONFIG(debug, debug|release) {
    DEFINES += LT_DEBUG_BUILD
} else {
    CONFIG  += release
    DEFINES += LT_RELEASE_BUILD
}

# MSVC：源码按 UTF-8 解释，避免中文字符串在源文件编码与执行字符集之间错位
msvc {
    QMAKE_CXXFLAGS += /utf-8
}

# 基线保护：本项目按 Qt 5.14.2 的 API 边界实现（见 docs/adr/0001-tech-stack.md §4）。
# 用更高版本 Qt 构建不一定是错的，但未在验证范围内，因此只提示、不阻断。
!equals(QT_MAJOR_VERSION, 5) {
    warning("LiteTools 基线为 Qt 5.14.2；当前 Qt 主版本为 $$QT_MAJOR_VERSION，请先核对 API 兼容性。")
}
equals(QT_MAJOR_VERSION, 5):lessThan(QT_MINOR_VERSION, 14) {
    warning("LiteTools 基线为 Qt 5.14.2；当前 Qt 版本低于 5.14，部分 API 可能不可用。")
}

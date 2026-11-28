# ADR-0001 技术栈与平台基线

- 状态：已接受（步骤 1 待审查）
- 日期：2026-11-28
- 影响步骤：2（骨架）、3（基础设施）、9（窗口与控件）、12（打包）、13（收尾）

## 1. 背景

LiteTools 是 Linux / Windows 双端的 Qt Widgets 工具集合应用，核心诉求是小体积、低常驻内存、插件可扩展、现代观感、开箱即用。宿主环境（使用者机器上的既有工程）已固定为 Qt 5.14.2 + qmake，因此技术栈不做"最新版本"取向，而以"与既有环境零冲突、双端行为可预期"为第一原则。

## 2. 决策

| 编号 | 决策 | 取值 | 备选 | 结论理由 |
|---|---|---|---|---|
| D1 | Qt 版本 | **Qt 5.14.2**（Widgets / Sql / Svg / Network / Concurrent） | Qt 5.15 / Qt 6.8 LTS | 与既有环境一致；不引入第二套 Qt 运行时；升级路径见 §5 |
| D2 | 构建系统 | **qmake**（`TEMPLATE = subdirs` + 共享 `.pri`） | CMake | 与既有工程一致；插件 target 用 `CONFIG += plugin` 即可；Qt 6 再迁 CMake |
| D3 | 语言标准 | **C++17** | C++14 | `std::optional`、`if constexpr`、结构化绑定可用；MSVC2017 15.7+ / GCC 7+ 满足 |
| D4 | 配置与业务数据 | **全部 SQLite**（单库 `litetools.db`） | QSettings(INI) + SQLite 分层；全 JSON | 见 ADR-0003；JSON 仅用于导入/导出，不作为运行时存储 |
| D5 | 日志 | **spdlog 1.12.x（header-only）** + Qt 消息处理器桥接 | 自研 Logger；spdlog 静态库 | 见 ADR-0003；header-only 免去二进制 ABI 匹配 |
| D6 | 插件机制 | `QPluginLoader` + `Q_DECLARE_INTERFACE`，插件为动态库 | 静态注册表；进程外插件 | 见 ADR-0002 |
| D7 | 插件接口粒度 | **1 个 `IPlugin` + 可选能力接口**（`qobject_cast` 探测） | 单一胖接口 | 第三方只实现最小集；能力可演进 |
| D8 | 宿主能力注入 | **`IHostContext` 注入 + 宿主内 `EventBus`** | 全局单例；插件自行链接宿主库 | 依赖倒置；插件不链接宿主实现（见 ADR-0002 §6） |
| D9 | 图标 | **SVG + 运行期着色**（`Qt Svg`） | 图标字体；多倍 PNG | 单色 SVG 一套适配深浅主题；无字体映射表负担 |
| D10 | 字体 | 系统 UI 字体栈 + 回退链，**不内置字体** | 内置 Inter/Noto | 控制体积；AppImage 字体缺失再按需内置（步骤 12 开关） |
| D11 | 主题 | 单份 QSS 模板 + 令牌替换 + `QPalette` 同步 | 两套完整 QSS；QSS 逐控件设置 | 见 ADR-0004 |
| D12 | 首个真实工具插件 | **剪贴板历史（clipboard）** | JSON 工具箱；批量重命名 | 用户指定；纯本地数据，能覆盖后台服务 + 页面 + 设置 + 存储四类能力 |

## 3. 平台基线

| 项 | Windows | Linux |
|---|---|---|
| 编译器 | MSVC 2017 15.9 / 2019（`/MD`，Release 优化） | GCC 9+ / Clang 10+ |
| Qt | 5.14.2 MSVC2017 64-bit 官方包 | 发行版包或官方 runfile，5.14.2 |
| 产物 | `LiteTools_x64/LiteTools.exe` + `LiteTools_x64/plugins/*.dll` | `LiteTools_x64/LiteTools` + `LiteTools_x64/plugins/lib*.so` |
| 数据目录 | `<exe>/data/`（不可写时回退 `%APPDATA%/LiteTools/`） | `<exe>/data/`（不可写时回退 XDG 数据目录） |
| 日志目录 | `<exe>/logs/`（不可写时回退 `%LOCALAPPDATA%/LiteTools/logs/`） | `<exe>/logs/`（不可写时回退 XDG state 目录） |
| 打包 | `windeployqt` + zip（可选 Inno Setup） | `linuxdeploy` + `linuxdeploy-plugin-qt` → AppImage；备选 CPack `.deb` |

## 4. Qt 5.14.2 能力边界（实现时不得假设更高版本 API）

| 能力 | 5.14.2 状态 | 本项目替代方案 |
|---|---|---|
| `QWindow::startSystemMove()` / `startSystemResize()` | **不存在**（5.15 引入） | Windows：`nativeEvent` 处理 `WM_NCHITTEST`，返回 `HTCAPTION` / `HTLEFT`…；Linux：自绘标题栏 + 鼠标事件计算命中边距（见 ADR-0004 §5） |
| 高 DPI | 需显式开启 | `main()` 在 `QApplication` 构造前设置 `AA_EnableHighDpiScaling`、`AA_UseHighDpiPixmaps`、`setHighDpiScaleFactorRoundingPolicy(PassThrough)` |
| `QWidget::screen()` | 5.14 起可用 | 可直接用；避免 `QDesktopWidget`（已废弃） |
| `QScopeGuard` / `QRandomGenerator` | 5.12 / 5.10 起可用 | 可用于资源清理与随机 ID |
| QSQLITE 驱动 | 随 Qt 发布 | 直接用；缺失时按 ADR-0003 §6 降级 |
| `QClipboard::dataChanged` | 可用 | 仅 GUI 线程使用（见 ADR-0002 §7） |
| `QFontDatabase::families()` | 可用 | 字体回退链检测（ADR-0004 §7） |
| Qt 6 专属（`QStringView` 部分重载、`QColorSpace` 新接口、CMake 集成） | 不可用 | 一律回避 |

## 5. 已知风险与升级路径

1. **Qt 5.14.2 已停止官方维护**：安全修复不再提供。风险接受前提是"内网/个人桌面工具"；若后续需对外分发，升级到 Qt 5.15.2（API 兼容度最高）再考虑 Qt 6 + CMake。代码中禁止使用"仅在 5.15/6 可用"的 API，以保留升级可能。
2. **qmake 在 Qt 6 中被弱化**：目录结构与 target 划分保持"迁移友好"（每个模块独立 `.pro`，无隐式跨模块源码引用），便于后续 1:1 映射到 CMake。
3. **Wayland 剪贴板限制**：Wayland 下应用失焦时通常无法读取系统剪贴板，剪贴板历史会漏记（X11 与 Windows 无此问题）。处理方式在步骤 10 决定：优先检测会话类型并提示，必要时提供"手动粘贴导入"兜底；不伪装成"支持所有 Wayland 合成器"。
4. **MSVC 运行库不匹配**：插件与宿主必须同为 `/MD` + 同一 Qt 构建。发布包只提供 MSVC2017 64-bit 版本，避免混搭。

## 6. 影响

- 步骤 2 的骨架按 qmake subdirs 组织（不是 CMake），工程位于 `LiteTools/LiteTools/`，产物统一到 `LiteTools_x64/`。
- 步骤 3 直接实现 SQLite 配置层与 spdlog 日志层，不再有 QSettings 层。
- 步骤 9 的无边框窗口需要平台分支实现（Windows 原生命中测试 + Linux 手工边距），工作量比 Qt 6 方案高，但不引入第三方库。
- 步骤 12 的 Linux 打包必须使用支持 Qt 5 的 `linuxdeploy-plugin-qt`。

## 7. 待办

- [ ] 步骤 1 审查通过后，按本文档建立目录（步骤 2）。
- [ ] 获取 spdlog 1.12.x 头文件（见交付说明的依赖清单）。

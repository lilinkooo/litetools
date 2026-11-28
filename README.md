# LiteTools

跨平台（Windows / Linux）通用桌面工具集合。基于 **Qt 5.14.2 Widgets**，qmake 多模块工程，
插件化扩展（`QPluginLoader` + 统一接口 + 纯头文件 SDK）。

> **当前进度：插件体系、剪贴板工具与常驻/快速唤起已就位。**
> 已完成：多模块骨架、日志与存储、主题、插件契约与启停、剪贴板历史页、托盘常驻、
> 全局快捷键与剪贴板快速面板（选中即粘贴）、打包脚本。
> 进行中：设置界面、跨平台收尾与性能基线。
> 构建与运行由使用者执行，仓库内不做"已验证可运行"的声明。

## 目录

```
LiteTools/                 # 仓库根（当前目录）
├─ LiteTools/              # qmake 工程（构建入口 LiteTools/LiteTools.pro）
│  ├─ LiteTools.pro
│  ├─ common.pri
│  ├─ src/
│  │  ├─ app/              # 可执行程序（装配层）
│  │  ├─ core/             # 宿主服务（静态库 litetools_core）
│  │  ├─ ui/               # 窗口与控件（静态库 litetools_ui）
│  │  └─ pluginsdk/        # 插件 SDK（header-only）
│  ├─ resources/           # qrc：图标、主题模板
│  └─ plugins/             # 插件工程（步骤 6 接入）
├─ LiteTools_x64/          # 编译产物
├─ scripts/                # 构建 / 清理脚本
├─ docs/                   # ADR 与约定
└─ dependence/             # 第三方依赖（git 忽略）
```

## 环境要求

| 项 | Windows | Linux |
|---|---|---|
| Qt | 5.14.2，模块 `core gui widgets sql network`（步骤 8 再加 `svg`） | 同左 |
| 编译器 | MSVC 2017 15.9+ / 2019，x64 | GCC 9+ |
| 构建 | `qmake` + `jom` 或 `nmake` | `qmake` + `make` |

后续依赖（步骤 3 起）：**spdlog 1.17.0（header-only）**，已放在 `dependence/spdlog/include/spdlog/`。
`dependence/` 已在 `.gitignore` 中，不随仓库分发（新环境需按 `docs/04` 重新放置）。

## 构建

### Windows（在 "x64 Native Tools Command Prompt" 中）

```powershell
# 在仓库根执行
.\scripts\build.ps1 -Config Release
# 或用 -QtDir 指定 Qt 根目录（含 bin\qmake.exe）
.\scripts\build.ps1 -Config Release -QtDir "D:\app\Qt\5.14.2\msvc2017_64"
```

### Linux（在仓库根执行）

```bash
./scripts/build.sh Release
```

### 手工（影子构建，可选）

> 手工构建前请先创建产物目录 `LiteTools_x64/`（两个脚本会自动创建），否则 `DESTDIR` 无落点。

```bat
:: Windows，工作目录为仓库根
mkdir LiteTools_x64
mkdir build\win-release && cd build\win-release
qmake ..\..\LiteTools\LiteTools.pro -spec win32-msvc "CONFIG+=release"
nmake
```

```bash
# Linux，工作目录为仓库根
mkdir -p LiteTools_x64 build/linux-release
cd build/linux-release
qmake ../../LiteTools/LiteTools.pro CONFIG+=release
make -j"$(nproc)"
```

## 运行

```bash
LiteTools_x64\LiteTools.exe      # Windows
./LiteTools_x64/LiteTools        # Linux
```

当前版本显示一个 1040×700 的占位窗口（标题、窗口图标、两行占位文案）。

数据与日志默认**就地保存**在程序目录：

```
LiteTools_x64/data/litetools.db
LiteTools_x64/logs/litetools.log
LiteTools_x64/plugins/
```

程序目录不可写时（例如装在 Program Files）会自动回退到用户目录并在日志中告警；
`--portable` 或 `portable.marker` 可强制就地模式（不可写则直接报错）。

### 托盘与后台常驻

- 标题栏关闭 / 最小化默认把窗口隐藏到托盘，进程与剪贴板监听继续运行；
- 左键单击托盘图标恢复窗口；右键菜单可切换这两个行为，或退出程序；
- 托盘不可用的桌面（如未安装扩展的 GNOME）自动退回"关闭即退出"，
  不会出现"窗口没了、也没有入口"的情况。

### 设置

导航底部「设置」可配置：主题、关闭/最小化是否隐藏到托盘、Linux 插件卸载策略，
并查看/打开数据、日志、插件目录。窗口大小与位置、最大化状态会自动记忆
（换显示器或拔掉副屏后会自动收回到主屏内）。

同一页还有「插件设置」分区：实现 `ISettingsPageProvider` 的插件会把自己的设置项
接进来（示例插件已演示），插件停用后分区立即消失。

### 剪贴板快速面板

- `Ctrl+Alt+V` 在光标附近弹出剪贴板面板，再按一次收起；
- `↑` / `↓` 选择，`Enter` 直接粘贴回唤起前的窗口；`Ctrl+Enter` 只复制；
  `Del` 删除、`Ctrl+P` 置顶、`Esc` 或点击面板外关闭；单击条目等同 `Enter`；
- Windows 与 Linux（X11）支持自动粘贴；Wayland 会话降级为"仅复制"，
  面板底部会说明原因；
- 快捷键可在「剪贴板」页修改、恢复默认或禁用；页面上的
  「打开面板」不依赖全局快捷键，Wayland 下也可用（手动打开时只复制，不自动粘贴）；
- 详细行为与验证方式见 [docs/04 §12](docs/04-构建与运行约定.md)。

### 命令行参数（当前阶段）

| 参数 | 作用 |
|---|---|
| `--verbose` | 日志降到 Debug 级别 |
| `--portable` | 强制数据/日志放程序目录，不允许回退 |
| `--data-dir <path>` | 覆盖数据目录（日志进 `<path>/logs`） |
| `--reset-config` | 启动时清空本地设置 |
| `--theme <light\|dark\|system>` | 设置主题并持久化 |
| `--list-plugins` | 列出插件及状态后退出（不显示窗口） |
| `--disable-plugin <id>` | 禁用插件（可重复，状态持久化） |
| `--enable-plugin <id>` | 启用插件（可重复，状态持久化） |

## 关于旧模板

原来的 `LiteTools/LiteTools.pro` 与 `main.cpp`、`widget.*` 是 Qt Creator 默认模板生成的单文件工程，
已被本多模块工程替换，旧源码可从仓库首个提交 `572e713` 取回。
`LiteTools/LiteTools.pro.user` 是 IDE 自动生成的用户配置，可随时删除重建。

## 插件开发

```powershell
# 从模板生成新插件（Windows）
.\scripts\new-plugin.ps1 -Name my-tool -Title "我的工具"
```

```bash
# Linux
./scripts/new-plugin.sh my-tool com.litetools.mytool "我的工具"
```

生成后在 Qt Creator 里 Run qmake 并构建，产物自动输出到 `LiteTools_x64/plugins/`，
启动应用即可在导航中看到新页面；启停与失败原因可在「插件管理」页查看。

- 模板：`templates/plugin-template/`
- 完整指南：[docs/插件开发指南.md](docs/插件开发指南.md)
- 参考实现：`LiteTools/plugins/hello/`（最小契约）、`LiteTools/plugins/clipboard/`（真实工具）

## 打包

```powershell
# Windows：windeployqt + 插件 + zip（可选 -MakeInstaller 生成 Inno Setup 安装包）
.\scripts\package-windows.ps1
```

```bash
# Linux：linuxdeploy + linuxdeploy-plugin-qt -> AppImage
./scripts/package-linux.sh
```

产物在仓库根 `dist/`（git 忽略），版本号取自 `LiteTools/src/core/version.h`。
依赖与干净环境验证清单见 [docs/04-构建与运行约定.md](docs/04-构建与运行约定.md) §9。

## 文档

- [技术栈与平台基线](docs/adr/0001-tech-stack.md)
- [插件契约与 ABI](docs/adr/0002-plugin-abi.md)
- [持久化与日志](docs/adr/0003-storage-and-logging.md)
- [UI 体系与主题](docs/adr/0004-ui-and-theme.md)
- [目录结构与命名约定](docs/03-目录结构与命名约定.md)
- [构建与运行约定](docs/04-构建与运行约定.md)

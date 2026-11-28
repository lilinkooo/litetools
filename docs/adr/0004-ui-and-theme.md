# ADR-0004 UI 体系与主题

- 状态：已接受（步骤 1 待审查）
- 影响步骤：8（主题）、9（窗口与控件）、10（插件 UI）

## 1. 总体策略

Qt Widgets 的"现代感"不能靠换一套控件库，而靠三件事的纪律：

1. **设计令牌唯一来源**：颜色、圆角、间距、字号、动效时长全部来自 `ThemeTokens`，代码里不出现字面量色值。
2. **QSS 只负责"能声明"的部分**：边框、圆角、内边距、字体、背景、状态色；阴影、光晕、过渡动画交给自绘。
3. **原生控件必须被覆盖到**：`QPalette` 同步，否则深色主题下弹窗、菜单、滚动条会露白。

## 2. 令牌与主题资源

```
src/core/theme/
  ThemeTokens.h/.cpp        令牌集合 + 浅/深两套值
  ThemeManager.h/.cpp       构建 QSS、生成 QPalette、发信号、持久化、跟随系统
resources/themes/
  theme.qss.in              单份模板：@bg-canvas、@text-primary、@accent …
```

- 模板中占位符形如 `@token-name`；`ThemeManager` 用令牌表做**一次性字符串替换**，结果 `QApplication::setStyleSheet()`。
- 尺寸类令牌的值带单位（如 `8px`），`IThemeAccess::metric()` / `ThemeManager::metric()` 会去掉单位返回整数。
- QSS **全局只设一次**（切换主题时整体替换）；禁止对单个控件 `setStyleSheet`（会破坏继承与性能）。
- 自绘控件通过 `ThemeManager::tokens()` 取色，`themeChanged` 信号触发 `update()`。
- 切换顺序：更新令牌 → 重建 QSS → `setStyleSheet` → `setPalette` → 发 `themeChanged` → 顶窗 `update()`。
- 主题值持久化在 `settings` 表 `appearance/theme = system|light|dark`。

## 3. QPalette 映射（必须覆盖）

| 角色 | 取值 |
|---|---|
| `Window` / `Base` / `AlternateBase` | 画布背景 / 输入背景 |
| `Text` / `WindowText` / `ButtonText` | 主文本 |
| `Button` | 控件底色 |
| `Highlight` / `HighlightedText` | 强调色 / 反色文本 |
| `PlaceholderText` | 次要文本 |
| `ToolTipBase` / `ToolTipText` | 浮层背景 / 文本 |
| `Disabled` 组 | 文本 40% 透明度混合后的实色（Qt 5 的 disabled 不支持 alpha 时用混合色） |

- 同时设置 `QApplication::setStyle("Fusion")`：Windows 原生 `windowsvista` 样式会忽略大部分 QSS 细节（尤其 `QPushButton`、`QScrollBar`），Fusion 在双端行为一致，是 Widgets 现代化的前提。
- 高 DPI：`AA_EnableHighDpiScaling` + `AA_UseHighDpiPixmaps` + `PassThrough` 取整策略；图标按 `devicePixelRatio` 生成。

## 4. 令牌清单（初版）

| 组 | 令牌 |
|---|---|
| 背景 | `bg-canvas`、`bg-surface`、`bg-elevated`、`bg-hover`、`bg-pressed`、`bg-selected` |
| 文本 | `text-primary`、`text-secondary`、`text-muted`、`text-disabled`、`text-inverse` |
| 描边 | `border-subtle`、`border-default`、`border-strong`、`border-focus` |
| 强调 | `accent`、`accent-hover`、`accent-pressed`、`accent-subtle` |
| 状态 | `success`、`warning`、`danger`、`info` |
| 圆角 | `radius-sm`(4)、`radius-md`(8)、`radius-lg`(12)、`radius-pill`(999) |
| 间距 | `space-1`(4) … `space-8`(32) |
| 字号 | `font-xs`(11)、`font-sm`(12)、`font-md`(13)、`font-lg`(16)、`font-xl`(20)、`font-2xl`(24) |
| 动效 | `motion-fast`(120ms)、`motion-normal`(180ms)、`motion-slow`(240ms) |

浅色与深色各一套值；对比度按 WCAG AA（正文 ≥ 4.5:1）校验，焦点环必须可见。

## 5. 无边框窗口（Qt 5.14.2 约束）

5.14.2 **没有** `QWindow::startSystemMove/Resize`，必须自行实现，但保留"系统边框"兜底：

```
FramelessWindow
├─ 标题栏（自绘：图标、标题、最小化/最大化/关闭、可拖拽区）
├─ 内容区（QStackedWidget）
├─ 边缘命中区（8 方向，8px 内）
└─ 平台分支
   ├─ Windows：nativeEvent 处理 WM_NCCALCSIZE / WM_NCHITTEST，返回 HTCAPTION/HTLEFT…，交给系统完成拖动与缩放（最稳、支持 Aero Snap）
   └─ Linux：鼠标事件 + 光标切换 + 手动 setGeometry；保留窗口管理器的最小尺寸约束
```

- 默认开启无边框；配置项 `ui/useNativeFrame` 可退回系统边框（用于个别窗口管理器/远程桌面下异常时的兜底）。
- 圆角：内容区自绘圆角 + `WA_TranslucentBackground` 在部分平台代价高，**默认不做全窗透明圆角**；仅在 Windows 11 使用 DWM 圆角属性，其余平台用方角（避免 AgentEarth 遇到的"透明窗口残影/黑角"类问题）。
- 最大化/还原必须处理工作区（`QScreen::availableGeometry`），不能盖住任务栏。
- 双击标题栏最大化/还原，`Alt+F4` 与系统快捷键保持可用。

## 6. 控件清单（步骤 9 交付）

自绘/半自绘：`SideNav`、`NavItem`、`PageHeader`、`Card`、`IconButton`、`TextButton`、`ToggleSwitch`、`SearchBox`、`Tag`、`Toast`、`EmptyState`、`BusyIndicator`、`ScrollBar`（QSS 细条 + 悬停加宽）、`SegmentedControl`（分段选择）、`ToolTip`（统一样式）。

技术约定：
- 统一基类 `ThemedWidget`：构造时 `setAttribute(Qt::WA_Hover)`，`themeChanged` 时 `update()`。
- 动画只用 `QPropertyAnimation`/`QVariantAnimation`，时长取令牌；控件隐藏时停止动画。
- 不用 `QGraphicsDropShadowEffect`（离屏渲染，滚动/多实例时明显掉帧）；阴影用预渲染九宫格或干脆用 1px 描边 + 层级底色。
- 所有可交互控件必须：有焦点框、支持键盘 Tab 顺序、`accessibleName` 可读。
- 自绘控件通过 `Q_PROPERTY` + `qproperty-` 暴露可 QSS 化的属性（如 `cardRadius`），其余样式走令牌。

## 7. 字体与图标

- 字体：`QFontDatabase` 检测回退链（Win：Segoe UI Variable → Segoe UI → Microsoft YaHei UI；Linux：Noto Sans CJK SC → Source Han Sans SC → WenQuanYi Micro Hei），最终 `QApplication::font()` 兜底。
- 字号只从令牌取；不写 `setPointSize(9)` 这类字面量。
- 图标：`IconService` 读取 `:/icons/*.svg`，按 16/20/24/32 与 DPR 渲染为 `QPixmap`，用 `CompositionMode_SourceIn` 着色后缓存（key = 名称+尺寸+DPR+颜色）。
- 图标缺失时降级为占位字形并记 WARN，不崩溃。
- 不使用图标字体（理由见下）：字体映射表对第三方插件是额外负担、基线难对齐、高 DPI 下发虚。

## 8. 动效预算

| 场景 | 时长 | 曲线 |
|---|---|---|
| hover / press 背景 | 120ms | OutCubic |
| 页面切换（淡入 + 4px 位移） | 180ms | OutCubic |
| Toast 进出 | 180/140ms | OutCubic/InCubic |
| 侧栏展开收起 | 200ms | InOutCubic |

禁止在 `resizeEvent`、滚动、批量插入列表项时启动动画。

## 9. 与 AgentEarth 的差异

| AgentEarth | LiteTools |
|---|---|
| QML + Theme.qml 令牌 | C++ `ThemeTokens` + QSS 模板 + `QPalette` |
| QSS 从 CWD 相对路径读 | 全部 qrc 内置 |
| 透明分层窗口 + 全圆角（踩过残影/黑角坑） | 默认不做全窗透明圆角；Windows 11 用 DWM |
| QML 自绘滚动条 | QSS 细条 + 悬停加宽（维护成本更低） |
| 无图标体系（固定 png 路径） | `IconService` + SVG 着色 + 缓存 |

## 10. 待办

- [ ] 步骤 8 先做"主题切换 + 演示页"，确认令牌替换与 QPalette 正确后再做控件。
- [ ] 步骤 9 在双端分别验证无边框拖动/缩放/最大化与 125%/150% 缩放。

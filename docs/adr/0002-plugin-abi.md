# ADR-0002 插件契约与 ABI

- 状态：已接受（步骤 1 待审查）
- 影响步骤：4（SDK 头）、5（加载器与注册中心）、6（宿主上下文与示例）、7（管理页）、11（模板）

## 1. 目标

1. 第三方插件**只依赖一个 header-only 的 SDK**（`src/pluginsdk/`）与 Qt，不链接宿主任何实现库。
2. 宿主能**不加载插件代码**就列出插件（读静态元数据），从而做到"启动不实例化未使用插件"。
3. 接口可版本演进：宿主能明确拒绝不兼容插件，而不是崩溃。
4. 生命周期清晰：加载、初始化、激活、停用、销毁各有唯一入口，退出时不泄漏、不悬空。

## 2. 接口分层

```
IPlugin                 必选：元数据 + initialize/activate/deactivate/shutdown
   ↑ 由插件类实现（QObject 派生）
IPageProvider           可选：向导航贡献页面（懒创建 QWidget）
ISettingsPageProvider   可选：向设置页贡献一页
IBackgroundService      可选：需要启停的后台工作（如剪贴板监听）
```

- 全部为**纯虚接口**，带 `Q_DECLARE_INTERFACE`，`qobject_cast` 探测能力。
- 插件类还必须实现 `Q_OBJECT` 与 `Q_PLUGIN_METADATA`。
- 不使用多重继承自 `QObject`（避免 moc 与 ABI 复杂化）：插件只有一个 `QObject` 基类 `PluginBase`（SDK 提供），能力接口作为纯接口被继承。

### 2.1 `IPlugin`（唯一必需接口）

```cpp
class IPlugin {
public:
    virtual ~IPlugin() = default;
    virtual PluginMetadata metadata() const = 0;      // 运行期元数据（与 metadata.json 必须一致）
    virtual bool initialize(IHostContext* host, QString* error) = 0;  // 注入宿主，失败必须回填 error
    virtual void activate() = 0;                       // 首次进入"可用"状态
    virtual void deactivate() = 0;                     // 停用（可能被重新激活）
    virtual void shutdown() = 0;                       // 不可逆收尾：停线程、断信号、释放资源
};
```

约定：
- `initialize` 只在加载后调用一次；返回 `false` 时宿主立即 `shutdown` 并丢弃该插件。
- `activate/deactivate` 可多次成对出现；**不得**在其中创建无法重复创建的资源。
- `shutdown` 之后不得再回调宿主；宿主在 `shutdown` 返回后才断开 `IHostContext` 引用。
- 所有方法都在**宿主 GUI 线程**调用（插件自建线程的收尾在 `shutdown` 内完成）。

### 2.2 能力接口

```cpp
struct PageDescriptor { QString id; QString title; QString iconName; int order; };

class IPageProvider {
public:
    virtual QList<PageDescriptor> pages() const = 0;
    virtual QWidget* createPage(const QString& pageId, QWidget* parent) = 0; // 首次导航时才调用
};

class ISettingsPageProvider { /* 同上，返回设置页描述与 QWidget* */ };

class IBackgroundService {
public:
    virtual bool start(QString* error) = 0;
    virtual void stop() = 0;
};
```

`createPage` 的返回对象归宿主所有（宿主负责 `delete`）；插件**不得**在 `shutdown` 之外持有该指针。

## 3. 元数据

### 3.1 静态元数据（`metadata.json`，随插件编译进二进制）

```json
{
  "id": "com.litetools.clipboard",
  "name": "剪贴板历史",
  "version": "1.0.0",
  "apiVersion": 2,
  "author": "LiteTools",
  "description": "记录剪贴板文本与图片，支持搜索、置顶与快速回填。",
  "category": "效率",
  "icon": ":/icons/clipboard.svg",
  "dependencies": [],
  "minHostVersion": "1.0.0"
}
```

- 宿主通过 `QPluginLoader::metaData()` 读取（Qt 5 中位于 `"MetaData"` 键），**不实例化插件**即可展示列表。
- `id` 规则：反向域名小写，唯一，不可变；改名等于换插件。
- `apiVersion` 与宿主 `pluginApiVersion()` 必须相等（不做范围匹配，避免歧义）。
- `dependencies` 为插件 id 列表，宿主按拓扑序激活，缺失依赖则拒绝加载。

### 3.2 IID

```
com.litetools.plugin.IPlugin/2.0
```

`Q_PLUGIN_METADATA(IID "com.litetools.plugin.IPlugin/2.0" FILE "metadata.json")`。IID 的主版本号只随"二进制契约不可兼容变更"提升；普通 API 增补走 `apiVersion`。

## 4. 加载与生命周期状态机

```
Discovered ──扫描──> Rejected（IID/API/依赖/重复 id 任一不满足，记录原因）
     │
     └──instance() 成功──> Loaded ──initialize() 成功──> Initialized
                                                         │
                                          activate() ────┴──> Active
                                                         │        │
                                                     deactivate() ─┘
                                                         │
                                                     shutdown() ──> Shutdown
```

- 扫描规则：`bin/plugins/` 下**扁平与一级子目录**两种布局都支持；用 `QLibrary::isLibrary()` 过滤（`*.dll` / `*.so` / `*.dylib`），不靠文件名猜。
- 加载顺序：先按 `dependencies` 拓扑排序，再按 `id` 字典序（保证确定性）。
- 单个插件失败**不影响**其它插件；全部错误进入 `PluginManager` 的错误列表并写日志。

## 5. 卸载策略（平台差异）

| 平台 | 默认行为 | 说明 |
|---|---|---|
| Windows | 允许真正 `unload()`（`QPluginLoader::unload`） | 前提：插件已 `shutdown`、页面 widget 已 `delete`、信号已断开 |
| Linux | **只做逻辑禁用**（`deactivate` + 隐藏页面），不 `dlclose` | `dlclose` 触发静态对象/TLS 析构，历史上有崩溃与内存破坏案例；通过配置项 `plugins/allowUnloadOnLinux` 显式开启并标注风险 |

无论哪个平台，"禁用"对用户表现为：导航项消失、后台服务停止、重启后保持禁用（状态存 `plugin_state` 表）。

## 6. 宿主能力注入：`IHostContext`

```cpp
class IHostContext {
public:
    virtual ~IHostContext() = default;
    virtual ILogger*        logger() = 0;                         // 插件日志（自动带插件 id 前缀）
    virtual IEventBus*      events() = 0;                         // 插件间解耦通信
    virtual IStorage*       storage() = 0;                        // 插件私有键值/数据表
    virtual IThemeAccess*   theme() = 0;                          // 只读令牌 + 变更信号
    virtual INotifier*      notifier() = 0;                       // Toast / 托盘提示
    virtual QWidget*        hostWindow() = 0;                     // 父窗口（禁止 reparent 到别处）
    virtual QString         pluginDataDir() const = 0;            // 插件私有目录（已创建）
    virtual void            requestNavigation(const QString& pageId) = 0;
};
```

原则：
- **插件不 include 宿主头文件**；`IHostContext.h` 是唯一的宿主入口，且只暴露接口。
- 宿主内部的日志、数据库、主题实现类不导出、不安装到全局命名空间。
- `IHostContext` 生命周期 = 从 `initialize` 到 `shutdown` 返回；插件不得长期缓存裸指针到不同线程。

### 6.1 事件总线

```cpp
using EventHandler = std::function<void(const QString& topic, const QVariantMap& payload)>;
class IEventBus {
public:
    virtual ~IEventBus() = default;
    virtual int  subscribe(const QString& topic, EventHandler handler) = 0;  // 返回订阅 id
    virtual void unsubscribe(int subscriptionId) = 0;
    virtual void publish(const QString& topic, const QVariantMap& payload) = 0;
};
```

- topic 命名：`<domain>/<event>`，如 `clipboard/itemAdded`、`theme/changed`。
- `publish` 默认**同步、GUI 线程**投递；跨线程发布由调用方 `QMetaObject::invokeMethod` 切回。
- 订阅者抛异常不允许穿透宿主：实现内 `try/catch` 并记日志。

## 7. 线程模型

1. 所有 `IPlugin` / 能力接口 / `IHostContext` 调用都在 GUI 线程。
2. 插件需要后台工作：自行起 `QThread`/`QtConcurrent`，在 `shutdown` 内 join；**不得**在后台线程直接操作 `QWidget`、`QClipboard`、`EventBus` UI 订阅回调之外的东西。
3. `IStorage` 明确标注：内部串行化，可在后台线程调用；返回的数据为值类型（`QVariant`/`QString`）。

## 8. 错误模型

- 加载期：`PluginLoadError { phase, pluginPath, message, detail }`，phase ∈ {Scan, Metadata, Instance, ApiVersion, Dependency, Initialize}。
- 运行期：插件 `initialize`/`start` 返回 `false` + 错误文本；其它运行期错误通过 `logger()->error()` 与 `notifier()` 上报。
- 任何路径都禁止 `qFatal`/`abort`，禁止吞异常。

## 9. 安全边界（必须写进开发文档）

插件是**本机原生代码**，没有沙箱。加载第三方插件等于执行任意代码。因此：
- 插件目录默认为 `bin/plugins/`，不自动搜索系统路径；
- 宿主不提供"从网络下载并加载插件"的能力；
- 插件管理页明确提示"仅加载可信来源插件"。

## 10. 与 AgentEarth 的差异（为什么改）

| AgentEarth | LiteTools | 原因 |
|---|---|---|
| 插件继承 `GeoPlugin`（含 OSG 事件签名），必须链接 SDK 库 | 纯接口 + header-only SDK，不链接宿主 | 插件二进制不绑定宿主实现，宿主可独立重构 |
| 元数据靠构造参数 | 元数据在 `metadata.json` 中静态可读 | 不实例化即可展示，启动更快 |
| 注册中心未被加载路径使用 | `PluginManager` 与 `PluginRegistry` 一体设计，扫描后必注册 | 避免"设计存在、集成缺失" |
| 只有 `activePlugin`，无停用/卸载 | 五态生命周期 + 平台化卸载策略 | 支持运行时治理与安全退出 |
| 失败仅 `qDebug` | 结构化错误 + 管理页可见 | 可诊断性 |

## 11. 待办

- [ ] 步骤 4 落地头文件后，用最小插件做一次编译验证（由你执行构建）。
- [ ] 步骤 5 实现扫描器时必须覆盖"子目录布局"与"非插件库文件"两种情况。

## 12. 修订记录

| 日期 | 变更 | 影响 |
|---|---|---|
| 2026-11-28 | API 2：`IHostContext` 增加 `globalShortcut()` 与 `inputInjector()`，IID 升至 `/2.0` | 旧插件（apiVersion 1）被明确拒绝；仓库内 hello / clipboard 与模板已同步到 2 |

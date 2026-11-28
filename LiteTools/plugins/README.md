# plugins/ —— 插件工程目录

本目录存放可独立构建的插件工程（每个插件一个子目录），由 `plugins/plugins.pro`
汇总，并已接入根工程 `LiteTools.pro` 的 `SUBDIRS`。

## 当前状态

| 步骤 | 内容 |
|---|---|
| 步骤 4（已完成） | `hello`：验证插件契约能编译（实现 `IPlugin` + `IPageProvider`） |
| 步骤 5（已实现，待验证） | `PluginManager`：扫描 `LiteTools_x64/plugins/`、校验 IID/apiVersion/依赖/重复 id、实例化并注册；**尚未 initialize/activate** |
| 步骤 6（已实现） | `HostContext` / `EventBus` / `PageRegistry`：插件 initialize → activate，页面完成注册 |
| 步骤 9（已实现，待验证） | 主窗口框架：无边框窗口、侧边导航、页面懒加载、Toast；`hello` 页面可在导航中打开 |
| 步骤 10 | `clipboard` 真实工具插件 |

## 一个插件工程的最小结构

```
plugins/<name>/
├─ <name>.pro            # TEMPLATE = lib; CONFIG += plugin
│                        # include(../../common.pri)
│                        # include(../../src/pluginsdk/pluginsdk.pri)
│                        # DESTDIR = $$BIN_DIR/plugins
├─ <name>_plugin.h/.cpp  # QObject + PluginBase + 可选能力接口
├─ metadata.json         # 静态元数据（Q_PLUGIN_METADATA 引用）
└─ <name>.qrc            # 可选：把 metadata.json 编进资源，供运行期读取
```

## 红线

- 插件**只能** include `src/pluginsdk/` 与 Qt 头文件；不得 include `src/core/`、`src/ui/`。
- 插件不链接宿主库；宿主重构不得要求插件重新编译（ABI 变更除外，需提升 apiVersion）。
- 元数据以 `metadata.json` 为唯一真来源，`metadata()` 应读取同一份内容。

详见 [docs/adr/0002-plugin-abi.md](../docs/adr/0002-plugin-abi.md)。

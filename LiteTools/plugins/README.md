# plugins/ —— 插件工程目录（预留）

本目录用于存放可独立构建的插件工程（每个插件一个子目录）。

**当前状态**：步骤 2 只建立目录，尚未接入根工程。

- 步骤 4 落地 `src/pluginsdk/` 的接口头文件；
- 步骤 5 实现 `PluginManager`（扫描 `bin/plugins/`）；
- 步骤 6 在本目录加入 `hello` 示例插件，并新建 `plugins/plugins.pro`
  （`TEMPLATE = subdirs`），同时把 `plugins` 加入根 `LiteTools.pro` 的 `SUBDIRS`；
- 步骤 10 加入 `clipboard` 插件。

## 一个插件工程的最小要求

```
plugins/<name>/
├─ <name>.pro          # TEMPLATE = lib; CONFIG += plugin c++17
│                      # DESTDIR = $$BIN_DIR/plugins
│                      # include(../../common.pri)
│                      # include(../../src/pluginsdk/pluginsdk.pri)
├─ <name>_plugin.h/.cpp
├─ metadata.json       # 静态元数据，被 Q_PLUGIN_METADATA 引用
└─ *.qrc               # 插件自有资源（图标等）
```

约定与红线见 [docs/adr/0002-plugin-abi.md](../docs/adr/0002-plugin-abi.md)：
插件只依赖 Qt 与 `pluginsdk`，**禁止** include 宿主实现头文件。

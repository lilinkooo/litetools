# ADR-0003 持久化与日志

- 状态：已接受（步骤 1 待审查）
- 影响步骤：3（基础设施）、10（剪贴板插件）、13（收尾）

## 1. 持久化：全部 SQLite

### 1.1 决策

应用配置、插件状态、业务数据**统一放在单个 SQLite 库**：

```
<dataDir>/litetools.db          -- 主库（WAL 模式）
<dataDir>/litetools.db-wal/-shm -- SQLite 运行时文件
```

- 驱动：Qt 自带的 `QSQLITE`（Qt 5.14.2 默认编译进 Qt Sql）。
- 访问方式：**单连接 + 互斥**。宿主只持有一个 `QSqlDatabase` 连接，所有 SQL 经 `Database` 门面串行执行；需要后台读写时投递到宿主工作线程，不在 GUI 线程做长事务。
- 模式：`PRAGMA journal_mode=WAL`、`PRAGMA synchronous=NORMAL`、`PRAGMA foreign_keys=ON`、`PRAGMA busy_timeout=3000`。
- JSON 只用于**导入/导出**（设置备份、剪贴板导出），不作为运行时存储。

> 注：原始需求中"全 SQLite / 全 JSON"两项并列，此处按**全 SQLite** 落地；若实际意图是全 JSON，只需替换本文 §1.2 与步骤 3 的存储实现，接口层（`IStorage` / `SettingsStore`）保持不变。

### 1.2 初始表结构（v1）

```sql
-- 元信息：库版本、创建时间、最近一次成功迁移
CREATE TABLE IF NOT EXISTS app_meta (
    key        TEXT PRIMARY KEY,
    value      TEXT NOT NULL
);

-- 应用设置：key/value，value 一律 TEXT（JSON 编码由调用方负责便于演进）
CREATE TABLE IF NOT EXISTS settings (
    key        TEXT PRIMARY KEY,
    value      TEXT NOT NULL,
    updated_at INTEGER NOT NULL
);

-- 插件状态：是否启用、上次错误、版本（用于升级提示）
CREATE TABLE IF NOT EXISTS plugin_state (
    plugin_id  TEXT PRIMARY KEY,
    enabled    INTEGER NOT NULL DEFAULT 1,
    version    TEXT,
    last_error TEXT,
    updated_at INTEGER NOT NULL
);

-- 插件私有 KV：避免每个插件建表，key 形如 "com.litetools.clipboard/maxItems"
CREATE TABLE IF NOT EXISTS plugin_kv (
    plugin_id  TEXT NOT NULL,
    key        TEXT NOT NULL,
    value      TEXT NOT NULL,
    updated_at INTEGER NOT NULL,
    PRIMARY KEY (plugin_id, key)
);
```

业务表（如剪贴板 `clipboard_items`）**由插件在步骤 10 通过 `IStorage` 申请创建**，宿主不预置业务表，避免核心库与插件耦合。业务数据是否与主库同文件：**同库、不同表**，通过 `plugin_kv`/业务表按 `plugin_id` 归属；不做"每插件一个 DB 文件"（备份与迁移会变复杂）。

### 1.3 版本与迁移

采用 AgentEarth 已验证的"两道保险"：

1. **版本化迁移**：版本号在 `PRAGMA user_version`；`MigrationRunner` 内置有序步骤列表，同一步骤所有语句成功才推进版本；"列/表已存在"按幂等跳过。
2. **列清单对齐**：每张表声明期望列，启动时用 `PRAGMA table_info` 核对，缺列补 `ALTER TABLE ... ADD COLUMN`（只加不删）。

新增字段的固定顺序（写入开发文档）：`kSchemaVersion + 1` → 追加迁移 SQL → 更新列清单 → 更新读写 SQL。

### 1.4 配置访问

```cpp
class SettingsStore {                 // 由 Database 提供，内部缓存
public:
    QVariant value(const QString& key, const QVariant& def = {}) const;
    void     setValue(const QString& key, const QVariant& value);   // 立即落库 + 发信号
    QStringList keys(const QString& prefix = {}) const;
    void     sync();                  // 显式刷盘（退出前）
};
```

- 内存缓存 + 写穿透：读取命中缓存，写入同时落库，避免启动后频繁 SQL。
- 值类型约定：`bool/int/double/QString/QStringList/QJsonObject` 统一序列化为 TEXT（`QJsonDocument` 或字面量），读取时按默认值类型还原。
- 键名规则：`<domain>/<name>`，如 `appearance/theme`、`plugins/allowUnloadOnLinux`、`window/geometry`。

### 1.5 损坏与降级

| 场景 | 处理 |
|---|---|
| 打不开数据库（权限/磁盘满/driver 缺失） | 记 ERROR，进入**内存模式**：配置读写退回默认值 + 内存缓存，界面顶部显示可关闭的告警条；应用仍可启动 |
| 打开时 `PRAGMA integrity_check` 失败 | 关闭连接，把文件重命名为 `litetools.db.corrupt-<timestamp>`，重建空库，记 ERROR 并提示用户备份位置 |
| 迁移中途失败 | 事务回滚，保留原库；应用以"降级只读"启动并禁用写配置的界面，避免继续破坏数据 |
| 退出时仍有未提交事务 | `sync()` + `close()`，WAL checkpoint |

### 1.6 备份与导出

- 设置页提供"导出设置（JSON）"与"导出剪贴板（JSON/CSV）"；导入仅做**新增或覆盖选择项**，不做全库替换。
- 启动时最多保留 3 份 `litetools.db.bak-*`（按需在步骤 3 实现，非必须）。

## 2. 日志：spdlog + Qt 桥接

### 2.1 决策

- 使用 **spdlog 1.12.x，header-only 模式**（`SPDLOG_HEADER_ONLY`），只用其核心 logger/sink/formatter，不使用异步 logger 的额外线程池（避免常驻线程）。
- `qInstallMessageHandler` 把 Qt 自身（含 `qWarning`、moc、QPA）输出转入 spdlog，保证**只有一个日志出口**。
- 控制台彩色 + 文件滚动双 sink。

### 2.2 输出目标

| 输出目标 | 目标 | 格式 |
|---|---|---|
| 控制台 | stdout | `HH:mm:ss.mmm [级别] [t线程] [分类] 消息`（Windows 转本地代码页，见下） |
| 文件 | `<logDir>/litetools.log`，单文件 5MB，保留 3 份滚动 | `YYYY-MM-DD HH:MM:SS.mmm [级别] [t线程] 消息`，UTF-8 |

> Windows 上控制台与 Qt Creator 的"应用程序输出"按系统 ANSI 代码页（简体中文为 GBK）解码字节流，直接输出 UTF-8 会乱码。因此 Windows 下控制台 sink 会把文本转成本地编码再写；**文件始终是 UTF-8**，用 VS Code 等工具打开即可正常显示中文。代价是 Windows 控制台没有 ANSI 颜色（Creator 输出面板本来也不解析颜色）。

- 级别：Release 默认 `info`，Debug 默认 `debug`；`--verbose` 提到 `debug`，环境变量 `LITETOOLS_LOG_LEVEL` 可覆盖（`trace|debug|info|warn|error`）。
- `flush_on(warn)`，`flush_every(3s)`；崩溃/退出前显式 `flush()`。
- 分类（Qt 侧用 `QLoggingCategory` 对齐）：`app`、`core.db`、`core.theme`、`plugin.loader`、`plugin.<id>`、`ui`。
- 敏感信息：不记录剪贴板正文、文件内容、令牌；只记录长度、hash 前缀、条目数。

### 2.3 依赖交付要求（需要你去获取）

本机与 `AgentEarth/dependence` 均**未发现 spdlog**，请提供其一：

| 方式 | 需要的东西 | 放置位置 | 说明 |
|---|---|---|---|
| A（推荐） | spdlog **1.17.0** 源码包头文件（仅需 `include/spdlog/**`） | `dependence/spdlog/include/spdlog/...` | header-only；qmake 中 `INCLUDEPATH += $$LT_DEPS_DIR/spdlog/include` + `DEFINES += SPDLOG_HEADER_ONLY`；无需编译库 |
| B | 预编译静态库 `spdlog.lib` / `libspdlog.a` + 头文件 | `dependence/spdlog/{include,lib}` | 需 `DEFINES += SPDLOG_COMPILED_LIB`，且 MSVC 运行库必须与宿主一致（`/MD`） |

硬性约束：
- 版本 ≥ 1.9 且 ≤ 1.12.x（1.13+ 更换/升级内置 fmt，未在本项目验证路径内）；
- 使用 spdlog **内置 fmt**，不要定义 `SPDLOG_FMT_EXTERNAL`（避免再引入 fmt 依赖）；
- C++17 编译（spdlog 最低要求 C++11，满足）。

未提供前，步骤 3 会先实现一个 `ILogger` 接口与**空实现**（仅 `qDebug`），spdlog 接入作为同一接口下的第二实现，可随时切换；这样步骤 3 不被依赖阻塞。

## 3. 目录与权限

默认**就地保存**：数据与日志都放在程序所在目录，便于便携使用和现场排查。

```
<exe>/data/litetools.db      配置与业务数据
<exe>/logs/litetools.log     日志
<exe>/plugins/               插件
```

- `--data-dir <path>`：整体覆盖数据目录（日志随之进 `<path>/logs`）。
- `--portable` 或程序目录下存在 `portable.marker`：强制就地模式；此时若目录不可写，
  **直接报错**，不做回退，避免"以为数据在旁边、其实写到了别处"。
- 未强制便携、且程序目录不可写（典型：装在 Program Files）：自动回退到平台标准目录，
  并在日志中告警：
  Windows `%APPDATA%/LiteTools`（数据）、`%LOCALAPPDATA%/LiteTools/logs`（日志）；
  Linux `~/.local/share/LiteTools`、`~/.local/state/LiteTools/logs`。
- 可写性用"创建并删除探针文件"判断，而不是只看 `QFileInfo::isWritable()`（Windows ACL 下两者可能不一致）。

## 4. 性能约束

- 配置读取必须在启动 100ms 预算内完成（单库 + 缓存，正常 < 10ms）。
- 剪贴板写入按批（≥200ms 合并或队列），避免高频复制导致 SQLite 频繁提交。
- 日志文件写入不在 GUI 线程做大量格式化；单条日志禁止拼接大对象（图片/长文本）。

## 5. 待办

- [ ] 你提供 spdlog（方式 A 或 B），或确认先用空实现。
- [ ] 步骤 3 实现迁移框架时，先用 v1 空库跑通"新建 → 版本写入 → 二次启动不重复迁移"。

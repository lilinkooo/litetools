#ifndef LITETOOLS_CORE_PLUGIN_PLUGIN_MANAGER_H
#define LITETOOLS_CORE_PLUGIN_PLUGIN_MANAGER_H

#include <QList>
#include <QMap>
#include <QObject>
#include <QString>
#include <QStringList>

#include <functional>
#include <memory>
#include <vector>

#include "litetools/plugin/IHostContext.h"
#include "litetools/plugin/plugin_metadata.h"

class QPluginLoader;
class QWidget;

namespace litetools {

namespace plugin {
class IPlugin;
class ISettingsPageProvider;
}

class PageRegistry;
class PluginStateStore;

//! 插件生命周期状态
enum class PluginState {
    Discovered,  //!< 已发现，尚未实例化
    Loaded,      //!< 已实例化，等待 initialize()
    Initialized, //!< initialize() 成功
    Active,      //!< activate() 后（导航可用、后台服务运行）
    Deactivated, //!< 已 deactivate()，等待 shutdown()
    Disabled,    //!< 用户禁用（不加载代码，状态持久化）
    Failed       //!< 加载或初始化失败
};

//! 已加载插件的运行期描述
struct PluginDescriptor
{
    QString filePath;
    QString id;
    plugin::PluginMetadata metadata;
    PluginState state = PluginState::Discovered;
    QString errorMessage;

    //! 探测到的可选能力：pages / settings / background
    QStringList capabilities;

    /*!
        \brief 设置页提供者（未实现 ISettingsPageProvider 时为 nullptr）。

        只在插件 Active 期间有效；shutdownAll() 会把它清空，
        因此宿主必须在停用插件时同步销毁对应的设置控件。
    */
    plugin::ISettingsPageProvider* settingsProvider = nullptr;

    //! 插件根对象；归 QPluginLoader 所有，本类不负责释放
    QObject* instance = nullptr;
};

//! 被拒绝的候选文件（不是插件、API 不匹配、缺依赖、重复 id 等）
struct PluginLoadError
{
    QString filePath;
    QString pluginId;
    QString message;
};

/*!
    \brief 插件扫描、校验、加载、初始化、激活、注册与卸载。

    全流程（ADR-0002 §4）：

        扫描 -> 预读元数据 -> IID/结构/apiVersion 校验 -> 重复 id
             -> 依赖检查 + 拓扑排序 -> 实例化 -> initialize() -> activate()
             -> 页面注册

    阶段划分：

      · `scanAndLoad()`：只到 Loaded，不碰宿主上下文；
      · `initializeAndActivate()`：由宿主在设置页/主窗口就绪后调用，
        为每个插件创建 HostContext 并推进到 Active；
      · `shutdownAll()` / `unloadAll()`：逆序停用并卸载。

    \note Linux 上给 loader 设置 PreventUnloadHint，避免 dlclose 引发的退出期崩溃；
          Windows 保持可卸载能力（步骤 7 的启用/禁用会用到）。
*/
class PluginManager : public QObject
{
    Q_OBJECT

public:
    struct ScanSummary
    {
        int candidates = 0;
        int loaded = 0;
        int disabled = 0;
        int rejected = 0;
    };

    struct ActivationSummary
    {
        int initialized = 0;
        int failed = 0;
        int pages = 0;
    };

    //! 为指定插件创建宿主上下文；由 Application 注入（含日志/事件/存储/宿主窗口）
    using HostContextFactory =
        std::function<std::unique_ptr<plugin::IHostContext>(const QString& pluginId)>;

    explicit PluginManager(QString pluginDirectory, QObject* parent = nullptr);
    ~PluginManager() override;

    ScanSummary scanAndLoad();

    void setHostContextFactory(HostContextFactory factory);
    void setPageRegistry(PageRegistry* registry);

    //! 启用状态存储；未设置时全部视为启用（测试/无数据库场景）
    void setStateStore(PluginStateStore* store);

    /*!
        \brief 是否允许在 Linux 上真正 dlclose 插件。

        默认 false：Linux 只在逻辑上禁用（保持库映射到进程退出），
        因为 dlclose 会触发静态对象/TLS 析构，历史上有崩溃案例。
    */
    void setAllowUnloadOnLinux(bool allow);

    //! 是否已经执行过 initializeAndActivate()
    bool isRuntimeStarted() const { return m_runtimeStarted; }

    /*!
        \brief 启用/禁用插件（会持久化，并触发一次重新扫描）。

        重新扫描是有意的：插件之间可能存在依赖，增量启停难以保证一致状态；
        当前插件规模下全量重建的代价可以接受。

        \return 操作是否成功；失败时写回原因
    */
    bool setPluginEnabled(const QString& pluginId,
                          bool enabled,
                          QString* errorMessage = nullptr);

    //! 重新扫描插件目录（保持当前的启用状态与运行期状态）
    void rescan();

    //! 对全部 Loaded 插件执行 initialize -> activate，并登记页面
    ActivationSummary initializeAndActivate();

    //! 逆序 deactivate -> shutdown，并移除页面登记（可重复调用）
    void shutdownAll();

    //! 先 shutdownAll，再卸载库（Windows 真卸载；Linux 保持映射）
    void unloadAll();

    QList<PluginDescriptor> descriptors() const;
    const PluginDescriptor* descriptor(const QString& id) const;
    QList<PluginLoadError> rejectedPlugins() const;

    //! 一个插件提供的设置页描述
    struct SettingsProvider
    {
        QString pluginId;
        QString pluginName;
        QString title;
        plugin::ISettingsPageProvider* provider = nullptr;
    };

    /*!
        \brief 当前处于 Active 且实现了 ISettingsPageProvider 的插件。

        \note 返回的 provider 指针只在插件 Active 期间有效；
              宿主在 pluginDeactivated 信号里必须同步销毁已创建的设置控件
              （此时插件仍存活，控件析构是安全的）。
    */
    QList<SettingsProvider> settingsProviders() const;

    //! 插件目录（供管理界面展示 / 打开）
    QString pluginDirectory() const { return m_pluginDirectory; }

signals:
    void pluginLoaded(const QString& pluginId);
    void pluginInitialized(const QString& pluginId);
    void pluginDeactivated(const QString& pluginId);
    void pluginRejected(const QString& filePath, const QString& reason);

private:
    struct Entry
    {
        PluginDescriptor descriptor;
        std::unique_ptr<QPluginLoader> loader;
        plugin::IPlugin* plugin = nullptr;
        std::unique_ptr<plugin::IHostContext> context;
    };

    void reject(const QString& filePath, const QString& pluginId, const QString& reason);

    QString m_pluginDirectory;
    std::vector<Entry> m_entries;
    QMap<QString, int> m_indexById;
    QList<PluginLoadError> m_errors;

    HostContextFactory m_contextFactory;
    PageRegistry* m_pageRegistry = nullptr;
    PluginStateStore* m_stateStore = nullptr;
    bool m_allowUnloadOnLinux = false;
    bool m_runtimeStarted = false;
};

} // namespace litetools

#endif // LITETOOLS_CORE_PLUGIN_PLUGIN_MANAGER_H

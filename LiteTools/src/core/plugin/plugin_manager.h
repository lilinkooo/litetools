#ifndef LITETOOLS_CORE_PLUGIN_PLUGIN_MANAGER_H
#define LITETOOLS_CORE_PLUGIN_PLUGIN_MANAGER_H

#include <QList>
#include <QMap>
#include <QObject>
#include <QString>
#include <QStringList>

#include <memory>
#include <vector>

#include "litetools/plugin/plugin_metadata.h"

class QPluginLoader;

namespace litetools {

//! 插件生命周期状态（步骤 5 只推进到 Loaded；initialize/activate 在步骤 6 接入）
enum class PluginState {
    Discovered,  //!< 已发现，尚未实例化
    Loaded,      //!< 已实例化，等待 initialize()
    Failed       //!< 加载失败（原因见 errorMessage）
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
    \brief 插件扫描、校验、加载与注册。

    处理流程（对应 ADR-0002 §4）：

        扫描目录 -> 预读静态元数据（不实例化）
                 -> IID / 结构 / apiVersion 校验
                 -> 重复 id 校验
                 -> 依赖检查（传递性） + 拓扑排序
                 -> 按序实例化 -> 能力探测 -> 注册

    设计要点：

      · 元数据校验阶段**不加载插件代码**，非法插件在 instance() 之前就被拒绝；
      · 单个插件失败不影响其它插件，错误汇总在 rejectedPlugins()；
      · 加载顺序由依赖决定、同级按 id 字典序，保证多次启动结果一致；
      · Linux 上给 loader 设置 PreventUnloadHint，避免 dlclose 引发的退出期崩溃；
        Windows 保持可卸载能力（步骤 7 的启用/禁用会用到）。

    \note 步骤 5 不调用 IPlugin::initialize()：宿主上下文（IHostContext）
          在步骤 6 落地后才会真正初始化并激活插件。
*/
class PluginManager : public QObject
{
    Q_OBJECT

public:
    struct ScanSummary
    {
        int candidates = 0; //!< 候选动态库数量
        int loaded = 0;     //!< 成功实例化并注册
        int rejected = 0;   //!< 被拒绝
    };

    explicit PluginManager(QString pluginDirectory, QObject* parent = nullptr);
    ~PluginManager() override;

    //! 清空并按当前目录重新扫描；可重复调用
    ScanSummary scanAndLoad();

    //! 卸载全部插件（Windows 真正 unload；Linux 保持映射直到进程退出）
    void unloadAll();

    QList<PluginDescriptor> descriptors() const;
    const PluginDescriptor* descriptor(const QString& id) const;
    QList<PluginLoadError> rejectedPlugins() const;

signals:
    void pluginLoaded(const QString& pluginId);
    void pluginRejected(const QString& filePath, const QString& reason);

private:
    struct Entry
    {
        PluginDescriptor descriptor;
        std::unique_ptr<QPluginLoader> loader;
    };

    void reject(const QString& filePath, const QString& pluginId, const QString& reason);

    QString m_pluginDirectory;
    std::vector<Entry> m_entries;
    QMap<QString, int> m_indexById;
    QList<PluginLoadError> m_errors;
};

} // namespace litetools

#endif // LITETOOLS_CORE_PLUGIN_PLUGIN_MANAGER_H

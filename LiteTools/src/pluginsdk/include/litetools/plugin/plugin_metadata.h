#ifndef LITETOOLS_PLUGIN_PLUGIN_METADATA_H
#define LITETOOLS_PLUGIN_PLUGIN_METADATA_H

#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>
#include <QString>
#include <QStringList>

#include "plugin_version.h"

namespace litetools {
namespace plugin {

/*!
    \brief 插件静态元数据。

    同一份数据有两个来源，必须保持一致：

      1. `metadata.json`（随插件编译进二进制，宿主不实例化插件即可读取）；
      2. 插件 `IPlugin::metadata()` 的返回值（运行期使用）。

    推荐做法见 plugins/hello：用 qrc 把 metadata.json 编进插件，
    `metadata()` 解析同一份文件，避免两处手写漂移。
*/
struct PluginMetadata
{
    //! 反向域名唯一标识，创建后不可变（改名等于换插件）
    QString id;

    QString name;
    QString version;

    //! 必须等于 LT_PLUGIN_API_VERSION
    int apiVersion = 0;

    QString author;
    QString description;
    QString category;

    //! 图标资源名（由宿主 IconService 解析），可为空
    QString icon;

    //! 依赖的其它插件 id；宿主按拓扑序激活
    QStringList dependencies;

    //! 期望的最低宿主版本（信息性；宿主当前按 apiVersion 精确匹配）
    QString minHostVersion;

    bool isValid() const
    {
        return !id.isEmpty() && !name.isEmpty() && !version.isEmpty();
    }

    //! 结构完整且 API 版本与宿主一致
    bool isCompatible() const
    {
        return isValid() && apiVersion == LT_PLUGIN_API_VERSION;
    }

    static PluginMetadata fromJson(const QJsonObject& object)
    {
        PluginMetadata metadata;
        metadata.id = object.value(QStringLiteral("id")).toString();
        metadata.name = object.value(QStringLiteral("name")).toString();
        metadata.version = object.value(QStringLiteral("version")).toString();
        metadata.apiVersion = object.value(QStringLiteral("apiVersion")).toInt(0);
        metadata.author = object.value(QStringLiteral("author")).toString();
        metadata.description = object.value(QStringLiteral("description")).toString();
        metadata.category = object.value(QStringLiteral("category")).toString();
        metadata.icon = object.value(QStringLiteral("icon")).toString();
        metadata.minHostVersion = object.value(QStringLiteral("minHostVersion")).toString();

        const QJsonArray dependencies = object.value(QStringLiteral("dependencies")).toArray();
        for (const QJsonValue& dependency : dependencies) {
            const QString id = dependency.toString();
            if (!id.isEmpty()) {
                metadata.dependencies.append(id);
            }
        }
        return metadata;
    }

    QJsonObject toJson() const
    {
        QJsonObject object;
        object.insert(QStringLiteral("id"), id);
        object.insert(QStringLiteral("name"), name);
        object.insert(QStringLiteral("version"), version);
        object.insert(QStringLiteral("apiVersion"), apiVersion);
        object.insert(QStringLiteral("author"), author);
        object.insert(QStringLiteral("description"), description);
        object.insert(QStringLiteral("category"), category);
        object.insert(QStringLiteral("icon"), icon);
        object.insert(QStringLiteral("minHostVersion"), minHostVersion);

        QJsonArray dependencyArray;
        for (const QString& dependency : dependencies) {
            dependencyArray.append(dependency);
        }
        object.insert(QStringLiteral("dependencies"), dependencyArray);
        return object;
    }
};

} // namespace plugin
} // namespace litetools

#endif // LITETOOLS_PLUGIN_PLUGIN_METADATA_H

#ifndef LITETOOLS_PLUGIN_PLUGIN_VERSION_H
#define LITETOOLS_PLUGIN_PLUGIN_VERSION_H

/*!
    \file plugin_version.h
    \brief 插件 ABI 的唯一版本来源。

    步骤 2 只落地版本常量与 IID，接口定义在步骤 4 补齐。
    插件与宿主必须在下列两项上完全一致：
      · LT_PLUGIN_IID          —— Q_DECLARE_INTERFACE / Q_PLUGIN_METADATA 的 IID
      · LT_PLUGIN_API_VERSION  —— 宿主与插件 metadata.json 的 apiVersion

    只做"相等"匹配，不做范围匹配：范围匹配会让"差一点兼容"变成运行期崩溃，
    而这里宁可明确拒绝加载。
*/

#define LT_PLUGIN_API_VERSION 1
#define LT_PLUGIN_IID "com.litetools.plugin.IPlugin/1.0"

namespace litetools {
namespace plugin {

//! 宿主实现的 API 版本；插件应把它写进 metadata.json 的 apiVersion 字段
inline int apiVersion()
{
    return LT_PLUGIN_API_VERSION;
}

//! 插件类的 Q_PLUGIN_METADATA 必须使用这个 IID
inline const char* pluginIid()
{
    return LT_PLUGIN_IID;
}

} // namespace plugin
} // namespace litetools

#endif // LITETOOLS_PLUGIN_PLUGIN_VERSION_H

#ifndef LITETOOLS_PLUGIN_PLUGIN_VERSION_H
#define LITETOOLS_PLUGIN_PLUGIN_VERSION_H

/*!
    \file plugin_version.h
    \brief 插件 ABI 的唯一版本来源。

    插件与宿主必须在下列两项上完全一致：

      · LT_PLUGIN_IID          —— 插件的 Q_PLUGIN_METADATA 必须写这个字符串
      · LT_PLUGIN_API_VERSION  —— metadata.json 的 apiVersion 必须等于它

    只做"相等"匹配，不做范围匹配：范围匹配会把"差一点兼容"变成运行期崩溃，
    这里宁可明确拒绝加载。

    \note 宏与字面量各留一份是有意的：`Q_PLUGIN_METADATA` 由 moc 解析，
          moc 不会展开这里定义的宏，因此插件里必须手写 IID 字面量；
          而 C++ 侧用宏避免拼写错误。
*/

#define LT_PLUGIN_API_VERSION 1
#define LT_PLUGIN_IID "com.litetools.plugin.IPlugin/1.0"

namespace litetools {
namespace plugin {

//! 宿主实现的插件 API 版本；写入 metadata.json 的 apiVersion
inline int apiVersion()
{
    return LT_PLUGIN_API_VERSION;
}

//! 插件 Q_PLUGIN_METADATA 应使用的 IID
inline const char* pluginIid()
{
    return LT_PLUGIN_IID;
}

} // namespace plugin
} // namespace litetools

#endif // LITETOOLS_PLUGIN_PLUGIN_VERSION_H

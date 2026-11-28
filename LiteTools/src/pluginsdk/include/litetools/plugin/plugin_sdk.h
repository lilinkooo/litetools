#ifndef LITETOOLS_PLUGIN_SDK_H
#define LITETOOLS_PLUGIN_SDK_H

/*!
    \file plugin_sdk.h
    \brief 插件 SDK 的伞形头文件。

    插件作者通常只需要：

        #include "litetools/plugin/plugin_sdk.h"

    该头文件只依赖 Qt（Core / Gui），不引用宿主任何实现头文件；
    插件工程只需 `include(../../src/pluginsdk/pluginsdk.pri)`。
*/

#include "plugin_version.h"
#include "plugin_metadata.h"
#include "page_descriptor.h"
#include "plugin_services.h"
#include "ISystemIntegration.h"
#include "IHostContext.h"
#include "IPlugin.h"
#include "IPageProvider.h"
#include "ISettingsPageProvider.h"
#include "IBackgroundService.h"
#include "PluginBase.h"

#endif // LITETOOLS_PLUGIN_SDK_H

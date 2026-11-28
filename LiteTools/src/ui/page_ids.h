#ifndef LITETOOLS_UI_PAGE_IDS_H
#define LITETOOLS_UI_PAGE_IDS_H

namespace litetools {

/*!
    \brief 宿主内置页面的 id。

    约定：插件页面 id 不得以 `__host.` 开头，避免与宿主页面冲突
    （PageRegistry 目前不校验这一点，属于插件开发者的约定）。
*/
inline constexpr const char* kPluginManagementPageId = "__host.manage-plugins";
inline constexpr const char* kSettingsPageId = "__host.settings";

} // namespace litetools

#endif // LITETOOLS_UI_PAGE_IDS_H

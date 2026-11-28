#include "app/application.h"

#include <QApplication>
#include <QCoreApplication>
#include <QStyle>
#include <QStyleFactory>

#include "version.h"

namespace litetools {

Application::Application(QApplication* app, QObject* parent)
    : QObject(parent)
    , m_app(app)
{
}

bool Application::initialize(QString* errorMessage)
{
    if (m_app == nullptr) {
        if (errorMessage != nullptr) {
            *errorMessage = QStringLiteral("QApplication 尚未创建，无法初始化应用。");
        }
        return false;
    }

    // 应用元信息：用于 QStandardPaths 的数据目录（后续步骤）、关于页与窗口标题
    QCoreApplication::setApplicationName(QStringLiteral("LiteTools"));
    QCoreApplication::setApplicationVersion(versionString());
    QCoreApplication::setOrganizationName(QStringLiteral("LiteTools"));
    QCoreApplication::setOrganizationDomain(QStringLiteral("litetools.com"));
    QApplication::setApplicationDisplayName(QStringLiteral("LiteTools"));

    // 双端一致的样式基线。
    // Windows 默认的 windowsvista 样式会忽略大量 QSS 细节（按钮、滚动条等），
    // Fusion 在 Windows / Linux 上表现一致，是 QSS 主题体系的前提（ADR-0004 §3）。
    if (QStyle* fusion = QStyleFactory::create(QStringLiteral("Fusion"))) {
        QApplication::setStyle(fusion);
    }

    // 步骤 3 起在此追加：路径服务 -> 日志 -> 数据库/配置 -> 主题 -> 插件管理器
    return true;
}

int Application::exec()
{
    return (m_app != nullptr) ? m_app->exec() : 1;
}

} // namespace litetools

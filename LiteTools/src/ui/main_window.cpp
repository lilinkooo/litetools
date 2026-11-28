#include "main_window.h"

#include <QIcon>
#include <QLabel>

namespace litetools {

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent)
{
    setObjectName(QStringLiteral("mainWindow"));
    setWindowTitle(QStringLiteral("LiteTools"));
    resize(1040, 700);
    setMinimumSize(760, 520);

    const QIcon appIcon(QStringLiteral(":/icons/app.svg"));
    if (!appIcon.isNull()) {
        setWindowIcon(appIcon);
    }

    // 占位内容：仅用于确认窗口与资源链路可用，步骤 9 整体替换
    auto* placeholder = new QLabel(this);
    placeholder->setObjectName(QStringLiteral("placeholderLabel"));
    placeholder->setAlignment(Qt::AlignCenter);
    placeholder->setText(QStringLiteral("LiteTools\n工程骨架已就绪，主界面将在后续步骤中替换"));
    setCentralWidget(placeholder);
}

} // namespace litetools

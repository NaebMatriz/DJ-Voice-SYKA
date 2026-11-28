#include "app/AppController.h"
#include "ui/MainWindow.h"
#include "ui/Theme.h"

#include <QApplication>
#include <QMessageBox>

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    QApplication::setOrganizationName(QStringLiteral("DJVoice"));
    QApplication::setOrganizationDomain(QStringLiteral("djvoice.local"));
    QApplication::setApplicationName(QStringLiteral("DJ Voice"));
    QApplication::setApplicationVersion(QStringLiteral("0.1.0"));

    djv::theme::apply(app);

    djv::AppController controller;
    QString error;
    if (!controller.initialize(&error)) {
        QMessageBox::critical(nullptr, QStringLiteral("DJ Voice"), error);
        return 1;
    }

    djv::MainWindow window(&controller);
    window.show();
    return app.exec();
}

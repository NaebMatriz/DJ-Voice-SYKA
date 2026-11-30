#include "app/AppController.h"
#include "i18n/Translator.h"
#include "ui/MainWindow.h"
#include "ui/Theme.h"
#include "ui/UiLanguage.h"

#include <QApplication>
#include <QIcon>
#include <QMessageBox>
#include <QSettings>

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    QApplication::setOrganizationName(QStringLiteral("DJVoice"));
    QApplication::setOrganizationDomain(QStringLiteral("djvoice.local"));
    QApplication::setApplicationName(QStringLiteral("DJ Voice"));
    QApplication::setApplicationVersion(QStringLiteral("0.1.0"));
    QApplication::setWindowIcon(QIcon(QStringLiteral(":/res/djvoice.png")));

    QSettings settings;
    djv::setLanguage(
        djv::languageFromCode(settings.value(QStringLiteral("ui/language"), QStringLiteral("ru"))
                                  .toString()));

    djv::theme::apply(app);

    djv::AppController controller;
    QString error;
    if (!controller.initialize(&error)) {
        QMessageBox::critical(nullptr, QStringLiteral("DJ Voice"), djv::T(error));
        return 1;
    }

    djv::MainWindow window(&controller);
    djv::translateWidgets(&window);
    window.show();
    return app.exec();
}

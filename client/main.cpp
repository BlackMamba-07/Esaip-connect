#include <QApplication>
#include <QFile>
#include <QWidget>

#include "Protocol.h"

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(Protocol::applicationName());

    // Tout le style visuel est centralisé dans style.qss (ressource Qt).
    QFile styleFile(QStringLiteral(":/style.qss"));
    if (styleFile.open(QIODevice::ReadOnly | QIODevice::Text))
        app.setStyleSheet(QString::fromUtf8(styleFile.readAll()));

    // Fenêtre provisoire : remplacée par LoginWindow en phase 3.
    QWidget window;
    window.setWindowTitle(Protocol::applicationName());
    window.setMinimumSize(800, 550);
    window.show();

    return app.exec();
}

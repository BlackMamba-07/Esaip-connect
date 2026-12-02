#include <QCoreApplication>
#include <QTextStream>

#include "Protocol.h"

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    QCoreApplication::setApplicationName(Protocol::applicationName() + QStringLiteral(" Server"));

    QTextStream out(stdout);
    out << Protocol::applicationName() << " - serveur, port " << Protocol::DefaultPort << Qt::endl;

    // Phase 0 : pas encore d'écoute réseau, donc pas de boucle d'événements.
    // En phase 2, on démarrera ChatServer puis on appellera app.exec().
    return 0;
}

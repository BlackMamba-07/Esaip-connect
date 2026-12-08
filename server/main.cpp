#include <QCommandLineParser>
#include <QCoreApplication>
#include <QDir>

#include "ChatServer.h"
#include "Database.h"
#include "Protocol.h"

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    QCoreApplication::setApplicationName(Protocol::applicationName() + QStringLiteral(" Server"));

    // Journal horodaté dans la console (jamais de mot de passe dedans).
    qSetMessagePattern(QStringLiteral("[%{time yyyy-MM-dd hh:mm:ss}] %{message}"));

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Serveur de messagerie ESAIP Connect"));
    parser.addHelpOption();
    const QCommandLineOption portOption(
        {QStringLiteral("p"), QStringLiteral("port")},
        QStringLiteral("Port d'écoute (défaut : %1).").arg(Protocol::DefaultPort),
        QStringLiteral("port"), QString::number(Protocol::DefaultPort));
    const QCommandLineOption dbOption(
        {QStringLiteral("d"), QStringLiteral("db")},
        QStringLiteral("Fichier SQLite (défaut : esaip.db à côté de l'exécutable)."),
        QStringLiteral("fichier"),
        QDir(QCoreApplication::applicationDirPath()).filePath(QStringLiteral("esaip.db")));
    parser.addOption(portOption);
    parser.addOption(dbOption);
    parser.process(app);

    bool portOk = false;
    const uint port = parser.value(portOption).toUInt(&portOk);
    if (!portOk || port == 0 || port > 65535) {
        qCritical().noquote() << "Port invalide :" << parser.value(portOption);
        return 1;
    }

    Database database;
    if (!database.open(parser.value(dbOption))) {
        qCritical().noquote() << "Base inaccessible :" << database.lastError();
        return 1;
    }

    ChatServer server(database);
    if (!server.start(static_cast<quint16>(port))) {
        qCritical().noquote() << "Écoute impossible sur le port" << port << ":" << server.errorString();
        return 1;
    }

    qInfo().noquote() << Protocol::applicationName() << "- serveur à l'écoute sur le port" << port;
    qInfo().noquote() << "Base :" << QDir::toNativeSeparators(parser.value(dbOption));
    qInfo().noquote() << "Ctrl+C pour arrêter.";
    return app.exec();
}

#include <QCommandLineParser>
#include <QCoreApplication>
#include <QDir>

#include "ChatServer.h"
#include "Database.h"
#include "Protocol.h"

#ifdef Q_OS_WIN
#include <windows.h>

// Qt écrit le journal dans le codage « ANSI » de Windows (1252 en français),
// alors que la console utilise par défaut l'ancien codage DOS (page 850) :
// les accents s'afficheraient mal (« Ó l'Úcoute »). On aligne la console sur
// le codage ANSI le temps de l'exécution, puis on rétablit l'ancien codage.
class ConsoleEncoding
{
public:
    ConsoleEncoding() : m_previous(GetConsoleOutputCP()) { SetConsoleOutputCP(GetACP()); }
    ~ConsoleEncoding() { SetConsoleOutputCP(m_previous); }

private:
    UINT m_previous;
};

// Ctrl+C ou fermeture de la console : on quitte proprement la boucle Qt
// (base fermée, codage de la console rétabli) au lieu d'un arrêt brutal.
// Appelé par Windows dans un autre thread ; QCoreApplication::quit() le permet.
BOOL WINAPI onConsoleClose(DWORD)
{
    QCoreApplication::quit();
    return TRUE;
}
#endif

int main(int argc, char *argv[])
{
#ifdef Q_OS_WIN
    const ConsoleEncoding consoleEncoding;
#endif
    QCoreApplication app(argc, argv);
#ifdef Q_OS_WIN
    SetConsoleCtrlHandler(onConsoleClose, TRUE);
#endif
    QCoreApplication::setApplicationName(Protocol::applicationName() + QStringLiteral(" Server"));
    QCoreApplication::setApplicationVersion(QStringLiteral(ESAIP_VERSION));

    // Journal horodaté dans la console (jamais de mot de passe dedans).
    qSetMessagePattern(QStringLiteral("[%{time yyyy-MM-dd hh:mm:ss}] %{message}"));

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Serveur de messagerie ESAIP Connect"));
    parser.addHelpOption();
    parser.addVersionOption(); // --version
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

    qInfo().noquote() << Protocol::applicationName() << ESAIP_VERSION
                      << "- serveur à l'écoute sur le port" << port;
    qInfo().noquote() << "Base :" << QDir::toNativeSeparators(parser.value(dbOption));
    qInfo().noquote() << "Ctrl+C pour arrêter.";
    const int code = app.exec();
    qInfo().noquote() << "Serveur arrêté.";
    return code;
}

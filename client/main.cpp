#include <QApplication>
#include <QFile>

#include "Animations.h"
#include "AppIcon.h"
#include "LoginWindow.h"
#include "MainWindow.h"
#include "NetworkClient.h"
#include "Protocol.h"

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(Protocol::applicationName());
    QApplication::setApplicationVersion(QStringLiteral(ESAIP_VERSION));
    // Icône de toutes les fenêtres (barre de titre, barre des tâches, Alt+Tab).
    QApplication::setWindowIcon(AppIcon::icon());

    // Tout le style visuel est centralisé dans style.qss (ressource Qt).
    QFile styleFile(QStringLiteral(":/style.qss"));
    if (styleFile.open(QIODevice::ReadOnly | QIODevice::Text))
        app.setStyleSheet(QString::fromUtf8(styleFile.readAll()));

    NetworkClient client;
    LoginWindow loginWindow(&client);
    MainWindow mainWindow(&client);

    // Connexion réussie : on passe à la fenêtre principale.
    QObject::connect(&loginWindow, &LoginWindow::loggedIn, [&](const QString &pseudo) {
        mainWindow.setCurrentUser(pseudo);
        // Passage en fondu d'une fenêtre à l'autre.
        Animations::fadeInWindow(&mainWindow);
        loginWindow.hide();
    });

    // Déconnexion volontaire : retour à l'écran de connexion.
    QObject::connect(&mainWindow, &MainWindow::logoutRequested, [&] {
        mainWindow.hide();
        loginWindow.reset();
        loginWindow.showInfo(QStringLiteral("Vous êtes déconnecté."));
        Animations::fadeInWindow(&loginWindow);
        client.disconnectFromServer();
    });

    // Coupure inattendue pendant la session : retour à l'écran de connexion
    // avec un message clair. (Après une déconnexion volontaire, la fenêtre
    // principale est déjà cachée : rien à faire.)
    QObject::connect(&client, &NetworkClient::disconnected, [&] {
        if (!mainWindow.isVisible())
            return;
        mainWindow.hide();
        loginWindow.reset();
        loginWindow.showError(QStringLiteral(
            "Connexion au serveur perdue. Vérifiez que le serveur est lancé, puis reconnectez-vous."));
        Animations::fadeInWindow(&loginWindow);
    });

    // Fermeture de l'application : on prévient le serveur proprement.
    QObject::connect(&app, &QApplication::aboutToQuit, &client, &NetworkClient::disconnectFromServer);

    Animations::fadeInWindow(&loginWindow);
    return app.exec();
}

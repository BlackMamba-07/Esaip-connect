#pragma once

#include <QHash>
#include <QHostAddress>
#include <QString>
#include <QTcpServer>

#include "AuthService.h"

class ClientSession;
class Database;

// Accepte les connexions, crée une ClientSession par client et tient la
// table des utilisateurs en ligne (pseudo -> session).
// Tout tourne dans un seul thread, piloté par la boucle d'événements Qt.
class ChatServer : public QTcpServer
{
    Q_OBJECT

public:
    explicit ChatServer(Database &database, QObject *parent = nullptr);

    bool start(quint16 port, const QHostAddress &address = QHostAddress::Any);

    AuthService &auth();

    // Faux si ce compte a déjà une session active (une seule par compte).
    bool setOnline(ClientSession *session, const QString &pseudo);
    bool isOnline(const QString &pseudo) const;
    int onlineCount() const;
    int sessionCount() const;

private slots:
    void onNewConnection();
    void onSessionClosed(ClientSession *session);

private:
    // Clé de la table : pseudo en minuscules, car l'unicité ignore la casse.
    static QString key(const QString &pseudo);

    AuthService m_auth;
    QHash<QString, ClientSession *> m_online;
    int m_sessionCount = 0;
};

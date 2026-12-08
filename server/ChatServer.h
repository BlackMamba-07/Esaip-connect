#pragma once

#include <QHash>
#include <QHostAddress>
#include <QString>
#include <QTcpServer>

#include "AuthService.h"
#include "ContactService.h"
#include "Protocol.h"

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
    ContactService &contacts();

    // Faux si ce compte a déjà une session active (une seule par compte).
    bool setOnline(ClientSession *session, const QString &pseudo);
    bool isOnline(const QString &pseudo) const;
    ClientSession *sessionFor(const QString &pseudo) const;
    int onlineCount() const;
    int sessionCount() const;

    // Contacts de cet utilisateur, chacun avec son statut actuel.
    QList<Protocol::ContactInfo> contactListFor(const QString &pseudo);

    // Envoie {"type":"status"} à ceux qui ont ce pseudo en contact et sont en ligne.
    void notifyStatus(const QString &pseudo, bool online);

private slots:
    void onNewConnection();
    void onSessionClosed(ClientSession *session);

private:
    // Clé de la table : pseudo en minuscules, car l'unicité ignore la casse.
    static QString key(const QString &pseudo);

    AuthService m_auth;
    ContactService m_contacts;
    QHash<QString, ClientSession *> m_online;
    int m_sessionCount = 0;
};

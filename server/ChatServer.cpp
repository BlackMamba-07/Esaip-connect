#include "ChatServer.h"

#include <QTcpSocket>

#include "ClientSession.h"

ChatServer::ChatServer(Database &database, QObject *parent)
    : QTcpServer(parent)
    , m_auth(database)
    , m_contacts(database)
{
    connect(this, &QTcpServer::newConnection, this, &ChatServer::onNewConnection);
}

bool ChatServer::start(quint16 port, const QHostAddress &address)
{
    return listen(address, port);
}

AuthService &ChatServer::auth()
{
    return m_auth;
}

ContactService &ChatServer::contacts()
{
    return m_contacts;
}

QList<Protocol::ContactInfo> ChatServer::contactListFor(const QString &pseudo)
{
    QList<Protocol::ContactInfo> list;
    for (const QString &contact : m_contacts.list(pseudo))
        list.append({contact, isOnline(contact)});
    return list;
}

void ChatServer::notifyStatus(const QString &pseudo, bool online)
{
    const QJsonObject event = Protocol::statusEvent(pseudo, online);
    for (const QString &watcher : m_contacts.watchers(pseudo)) {
        if (ClientSession *session = m_online.value(key(watcher)))
            session->send(event);
    }
}

bool ChatServer::setOnline(ClientSession *session, const QString &pseudo)
{
    const QString k = key(pseudo);
    if (m_online.contains(k))
        return false;
    m_online.insert(k, session);
    return true;
}

bool ChatServer::isOnline(const QString &pseudo) const
{
    return m_online.contains(key(pseudo));
}

ClientSession *ChatServer::sessionFor(const QString &pseudo) const
{
    return m_online.value(key(pseudo), nullptr);
}

int ChatServer::onlineCount() const
{
    return m_online.size();
}

int ChatServer::sessionCount() const
{
    return m_sessionCount;
}

void ChatServer::onNewConnection()
{
    while (hasPendingConnections()) {
        QTcpSocket *socket = nextPendingConnection();
        auto *session = new ClientSession(socket, this);
        connect(session, &ClientSession::closed, this, &ChatServer::onSessionClosed);
        ++m_sessionCount;
        qInfo().noquote() << "Nouvelle connexion :" << session->peerAddress();
    }
}

void ChatServer::onSessionClosed(ClientSession *session)
{
    // Même traitement pour un quit propre et pour une coupure brutale.
    if (session->isAuthenticated() && m_online.value(key(session->pseudo())) == session) {
        m_online.remove(key(session->pseudo()));
        qInfo().noquote() << session->pseudo() << "déconnecté";
        notifyStatus(session->pseudo(), false);
        // Phase 6 : retirer l'utilisateur de ses salons.
    } else {
        qInfo().noquote() << "Connexion fermée :" << session->peerAddress();
    }
    --m_sessionCount;
    // Pas de delete direct : on est peut-être encore dans un signal du socket.
    session->deleteLater();
}

QString ChatServer::key(const QString &pseudo)
{
    return pseudo.toLower();
}

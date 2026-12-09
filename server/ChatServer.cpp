#include "ChatServer.h"

#include <QTcpSocket>

#include "ClientSession.h"

ChatServer::ChatServer(Database &database, QObject *parent)
    : QTcpServer(parent)
    , m_auth(database)
    , m_contacts(database)
    , m_history(database)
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

HistoryService &ChatServer::history()
{
    return m_history;
}

RoomManager &ChatServer::rooms()
{
    return m_rooms;
}

void ChatServer::sendToRoom(const QString &room, const QJsonObject &message)
{
    for (const QString &member : m_rooms.members(room)) {
        if (ClientSession *session = m_online.value(key(member)))
            session->send(message);
    }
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
        // Il quitte ses salons ; les membres restants sont prévenus.
        // Un salon devenu vide est supprimé par RoomManager.
        for (const QString &room : m_rooms.leaveAll(session->pseudo()))
            sendToRoom(room, Protocol::leaveEvent(room, session->pseudo()));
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

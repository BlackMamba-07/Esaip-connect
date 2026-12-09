#pragma once

#include <QJsonObject>
#include <QObject>
#include <QString>

#include "LineBuffer.h"

class ChatServer;
class QTcpSocket;

// Une connexion d'un client. Possède son socket et son LineBuffer,
// connaît son état (anonyme ou authentifié), décode et valide les demandes.
class ClientSession : public QObject
{
    Q_OBJECT

public:
    ClientSession(QTcpSocket *socket, ChatServer *server);

    void send(const QJsonObject &message);

    bool isAuthenticated() const;
    QString pseudo() const;
    QString peerAddress() const;

signals:
    // Émis une seule fois, quelle que soit la cause (quit, coupure, ligne trop longue).
    void closed(ClientSession *session);

private slots:
    void onReadyRead();
    void onDisconnected();

private:
    void handle(const QJsonObject &message);
    void handleRegister(const QJsonObject &message);
    void handleLogin(const QJsonObject &message);
    void handleSearch(const QJsonObject &message);
    void handleAddContact(const QJsonObject &message);
    void handlePrivateMessage(const QJsonObject &message);
    void handleHistory(const QJsonObject &message);
    void handleJoin(const QJsonObject &message);
    void handleLeave(const QJsonObject &message);
    void handleRoomMessage(const QJsonObject &message);
    // Lit et valide le champ "room" ; renvoie le nom en minuscules, ou une
    // chaîne vide après avoir envoyé l'erreur adaptée.
    QString readRoom(const QJsonObject &message, const QString &request);
    void sendContactList();
    void sendError(const QString &request, const QString &code);
    void close();

    QTcpSocket *m_socket;
    ChatServer *m_server;
    LineBuffer m_buffer;
    QString m_pseudo;
    bool m_authenticated = false;
    bool m_closing = false;
    bool m_closedEmitted = false;
};

#pragma once

#include <QAbstractSocket>
#include <QDateTime>
#include <QJsonObject>
#include <QObject>
#include <QString>

#include "LineBuffer.h"
#include "Protocol.h"

class QTcpSocket;
class QTimer;

// Côté client du réseau : possède le socket, envoie les requêtes et
// transforme chaque message reçu en signal typé pour l'interface.
// Tout est asynchrone (aucun waitFor...) : l'interface ne gèle jamais.
class NetworkClient : public QObject
{
    Q_OBJECT

public:
    static constexpr int ConnectTimeoutMs = 5000;

    explicit NetworkClient(QObject *parent = nullptr);

    // Ferme toute connexion existante puis se connecte. Résultat annoncé par
    // le signal connected() ou connectionFailed().
    void connectToServer(const QString &host, quint16 port);

    // Déconnexion propre : envoie "quit" puis ferme.
    void disconnectFromServer();

    bool isConnected() const;
    bool isConnectedTo(const QString &host, quint16 port) const;
    // Pseudo renvoyé par le serveur au dernier login réussi (casse d'origine).
    QString loggedInPseudo() const;

    void send(const QJsonObject &message);
    void registerAccount(const QString &pseudo, const QString &password);
    void login(const QString &pseudo, const QString &password);
    void search(const QString &text);
    void addContact(const QString &pseudo);
    void requestContacts();
    void sendPrivateMessage(const QString &to, const QString &text);
    void joinRoom(const QString &room);
    void leaveRoom(const QString &room);
    void sendRoomMessage(const QString &room, const QString &text);
    void requestHistory(const QString &with);

signals:
    void connected();
    void connectionFailed(const QString &reason);
    // Fin d'une connexion qui avait réussi (quit, serveur arrêté, coupure).
    void disconnected();

    void requestSucceeded(const QString &request);
    void requestFailed(const QString &request, const QString &code, const QString &message);

    void searchResultReceived(const QStringList &users);
    void contactsReceived(const QList<Protocol::ContactInfo> &contacts);
    void statusChanged(const QString &pseudo, bool online);
    // Message reçu, ou écho d'un message qu'on a envoyé (time en UTC).
    void privateMessageReceived(const QString &from, const QString &to,
                                const QString &text, const QDateTime &time);
    // pseudo est entré dans le salon ; members : liste complète à jour.
    void roomJoined(const QString &room, const QString &pseudo, const QStringList &members);
    void roomLeft(const QString &room, const QString &pseudo);
    void roomMessageReceived(const QString &room, const QString &from,
                             const QString &text, const QDateTime &time);
    // Derniers messages échangés avec "with", du plus ancien au plus récent (F8).
    void historyReceived(const QString &with, const QList<Protocol::HistoryMessage> &messages);

private slots:
    void onConnected();
    void onReadyRead();
    void onDisconnected();
    void onErrorOccurred(QAbstractSocket::SocketError error);
    void onConnectTimeout();

private:
    void dispatch(const QJsonObject &message);
    void failConnection(const QString &reason);
    static QDateTime readTime(const QJsonObject &message);
    static QString describe(QAbstractSocket::SocketError error);

    QTcpSocket *m_socket;
    QTimer *m_connectTimer;
    LineBuffer m_buffer;
    QString m_host;
    quint16 m_port = 0;
    bool m_connecting = false;
    bool m_wasConnected = false;
    QString m_loggedInPseudo;
};

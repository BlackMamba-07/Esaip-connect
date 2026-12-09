#include "NetworkClient.h"

#include <QTcpSocket>
#include <QTimer>

#include "Protocol.h"

using namespace Protocol;

NetworkClient::NetworkClient(QObject *parent)
    : QObject(parent)
    , m_socket(new QTcpSocket(this))
    , m_connectTimer(new QTimer(this))
{
    m_connectTimer->setSingleShot(true);
    m_connectTimer->setInterval(ConnectTimeoutMs);

    connect(m_socket, &QTcpSocket::connected, this, &NetworkClient::onConnected);
    connect(m_socket, &QTcpSocket::readyRead, this, &NetworkClient::onReadyRead);
    connect(m_socket, &QTcpSocket::disconnected, this, &NetworkClient::onDisconnected);
    connect(m_socket, &QTcpSocket::errorOccurred, this, &NetworkClient::onErrorOccurred);
    connect(m_connectTimer, &QTimer::timeout, this, &NetworkClient::onConnectTimeout);
}

void NetworkClient::connectToServer(const QString &host, quint16 port)
{
    // Repartir d'un état propre, sans annoncer la fin de l'ancienne connexion.
    m_wasConnected = false;
    m_socket->abort();
    m_buffer.clear();
    m_loggedInPseudo.clear();

    m_host = host;
    m_port = port;
    m_connecting = true;
    m_connectTimer->start();
    m_socket->connectToHost(host, port);
}

void NetworkClient::disconnectFromServer()
{
    if (isConnected()) {
        send(quitRequest());
        m_socket->disconnectFromHost(); // envoie d'abord ce qui reste en attente
    } else {
        m_connecting = false;
        m_connectTimer->stop();
        m_socket->abort();
    }
}

bool NetworkClient::isConnected() const
{
    return m_socket->state() == QAbstractSocket::ConnectedState;
}

bool NetworkClient::isConnectedTo(const QString &host, quint16 port) const
{
    return isConnected() && m_host == host && m_port == port;
}

QString NetworkClient::loggedInPseudo() const
{
    return m_loggedInPseudo;
}

void NetworkClient::send(const QJsonObject &message)
{
    if (isConnected())
        m_socket->write(encode(message));
}

void NetworkClient::registerAccount(const QString &pseudo, const QString &password)
{
    send(registerRequest(pseudo, password));
}

void NetworkClient::login(const QString &pseudo, const QString &password)
{
    send(loginRequest(pseudo, password));
}

void NetworkClient::search(const QString &text)
{
    send(searchRequest(text));
}

void NetworkClient::addContact(const QString &pseudo)
{
    send(addContactRequest(pseudo));
}

void NetworkClient::requestContacts()
{
    send(contactsRequest());
}

void NetworkClient::sendPrivateMessage(const QString &to, const QString &text)
{
    send(privateMessageRequest(to, text));
}

void NetworkClient::joinRoom(const QString &room)
{
    send(joinRequest(room));
}

void NetworkClient::leaveRoom(const QString &room)
{
    send(leaveRequest(room));
}

void NetworkClient::sendRoomMessage(const QString &room, const QString &text)
{
    send(roomMessageRequest(room, text));
}

void NetworkClient::requestHistory(const QString &with)
{
    send(historyRequest(with));
}

void NetworkClient::onConnected()
{
    m_connectTimer->stop();
    m_connecting = false;
    m_wasConnected = true;
    emit connected();
}

void NetworkClient::onReadyRead()
{
    m_buffer.append(m_socket->readAll());
    for (const QByteArray &line : m_buffer.takeLines()) {
        // Un message illisible du serveur est ignoré plutôt que de tout couper.
        if (const std::optional<QJsonObject> message = decode(line))
            dispatch(*message);
    }
    if (m_buffer.hasOverflow())
        m_socket->abort(); // serveur défaillant : on coupe, disconnected() suivra
}

void NetworkClient::dispatch(const QJsonObject &message)
{
    const QString type = message.value("type").toString();
    if (type == Type::Ok) {
        if (message.value("request").toString() == Type::Login && hasString(message, "pseudo"))
            m_loggedInPseudo = message.value("pseudo").toString(); // avant le signal
        emit requestSucceeded(message.value("request").toString());
    } else if (type == Type::Error) {
        emit requestFailed(message.value("request").toString(),
                           message.value("code").toString(),
                           message.value("message").toString());
    } else if (type == Type::SearchResult) {
        emit searchResultReceived(toStringList(message.value("users")));
    } else if (type == Type::Contacts) {
        emit contactsReceived(parseContactList(message));
    } else if (type == Type::Status && hasString(message, "pseudo")) {
        emit statusChanged(message.value("pseudo").toString(), message.value("online").toBool());
    } else if (type == Type::PrivateMsg && hasString(message, "from") && hasString(message, "to")
               && hasString(message, "text")) {
        emit privateMessageReceived(message.value("from").toString(), message.value("to").toString(),
                                    message.value("text").toString(), readTime(message));
    } else if (type == Type::Join && hasString(message, "room") && hasString(message, "pseudo")) {
        emit roomJoined(message.value("room").toString(), message.value("pseudo").toString(),
                        toStringList(message.value("members")));
    } else if (type == Type::Leave && hasString(message, "room") && hasString(message, "pseudo")) {
        emit roomLeft(message.value("room").toString(), message.value("pseudo").toString());
    } else if (type == Type::RoomMsg && hasString(message, "room") && hasString(message, "from")
               && hasString(message, "text")) {
        emit roomMessageReceived(message.value("room").toString(), message.value("from").toString(),
                                 message.value("text").toString(), readTime(message));
    } else if (type == Type::History && hasString(message, "with")) {
        emit historyReceived(message.value("with").toString(), parseHistory(message));
    }
}

QDateTime NetworkClient::readTime(const QJsonObject &message)
{
    // Heure fixée par le serveur ; à défaut, l'heure de réception.
    const QDateTime time = parseTime(message.value("time").toString());
    return time.isValid() ? time : QDateTime::currentDateTimeUtc();
}

void NetworkClient::onDisconnected()
{
    if (!m_wasConnected)
        return;
    m_wasConnected = false;
    emit disconnected();
}

void NetworkClient::onErrorOccurred(QAbstractSocket::SocketError error)
{
    // Une fois connecté, une erreur (coupure...) est suivie de disconnected().
    if (m_connecting)
        failConnection(describe(error));
}

void NetworkClient::onConnectTimeout()
{
    if (!m_connecting)
        return;
    failConnection(QStringLiteral("Le serveur ne répond pas. Vérifiez l'adresse et que le serveur est lancé."));
    m_socket->abort();
}

void NetworkClient::failConnection(const QString &reason)
{
    m_connecting = false;
    m_connectTimer->stop();
    emit connectionFailed(reason);
}

QString NetworkClient::describe(QAbstractSocket::SocketError error)
{
    switch (error) {
    case QAbstractSocket::ConnectionRefusedError:
        return QStringLiteral("Serveur injoignable : connexion refusée. Vérifiez le port et que le serveur est lancé.");
    case QAbstractSocket::HostNotFoundError:
        return QStringLiteral("Adresse du serveur introuvable.");
    case QAbstractSocket::NetworkError:
        return QStringLiteral("Réseau inaccessible.");
    case QAbstractSocket::SocketTimeoutError:
        return QStringLiteral("Le serveur ne répond pas.");
    default:
        return QStringLiteral("Connexion impossible au serveur.");
    }
}

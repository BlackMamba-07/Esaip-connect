#include "ClientSession.h"

#include <QTcpSocket>

#include "AuthService.h"
#include "ChatServer.h"
#include "Protocol.h"

using namespace Protocol;

ClientSession::ClientSession(QTcpSocket *socket, ChatServer *server)
    : QObject(server)
    , m_socket(socket)
    , m_server(server)
{
    // La session devient propriétaire du socket : il sera détruit avec elle.
    m_socket->setParent(this);
    connect(m_socket, &QTcpSocket::readyRead, this, &ClientSession::onReadyRead);
    connect(m_socket, &QTcpSocket::disconnected, this, &ClientSession::onDisconnected);
}

void ClientSession::send(const QJsonObject &message)
{
    if (!m_closing)
        m_socket->write(encode(message));
}

bool ClientSession::isAuthenticated() const
{
    return m_authenticated;
}

QString ClientSession::pseudo() const
{
    return m_pseudo;
}

QString ClientSession::peerAddress() const
{
    // Le serveur écoute en IPv4 et IPv6 : une adresse IPv4 arrive sous la forme
    // "::ffff:127.0.0.1". On la ramène à "127.0.0.1" pour un journal lisible.
    const QHostAddress address = m_socket->peerAddress();
    bool isIpv4 = false;
    const quint32 ipv4 = address.toIPv4Address(&isIpv4);
    return isIpv4 ? QHostAddress(ipv4).toString() : address.toString();
}

void ClientSession::onReadyRead()
{
    m_buffer.append(m_socket->readAll());

    for (const QByteArray &line : m_buffer.takeLines()) {
        if (m_closing)
            return; // après un quit, les lignes suivantes sont ignorées

        const std::optional<QJsonObject> message = decode(line);
        if (!message) {
            sendError(QString(), ErrorCode::BadFormat);
            continue; // un JSON invalide n'est pas une raison de couper
        }
        handle(*message);
    }

    if (m_buffer.hasOverflow()) {
        qWarning().noquote() << "Ligne trop longue, connexion fermée :" << peerAddress();
        close();
    }
}

void ClientSession::handle(const QJsonObject &message)
{
    const QString type = message.value("type").toString();

    if (type == Type::Quit) {
        close();
        return;
    }

    if (!m_authenticated) {
        if (type == Type::Register)
            handleRegister(message);
        else if (type == Type::Login)
            handleLogin(message);
        else
            sendError(type, ErrorCode::NotAuthenticated);
        return;
    }

    if (type == Type::Register || type == Type::Login) {
        sendError(type, ErrorCode::AlreadyConnected);
        return;
    }

    // Les autres demandes (contacts, messages, salons) arrivent aux phases 4 à 6.
    sendError(type, ErrorCode::BadFormat);
}

void ClientSession::handleRegister(const QJsonObject &message)
{
    if (!hasString(message, "pseudo") || !hasString(message, "password")) {
        sendError(Type::Register, ErrorCode::BadFormat);
        return;
    }
    const QString pseudo = message.value("pseudo").toString();
    const QString error = m_server->auth().registerUser(pseudo, message.value("password").toString());
    if (!error.isEmpty()) {
        sendError(Type::Register, error);
        return;
    }
    // Pas de connexion automatique : le client doit ensuite envoyer "login".
    qInfo().noquote() << "Compte créé :" << pseudo;
    send(okReply(Type::Register));
}

void ClientSession::handleLogin(const QJsonObject &message)
{
    if (!hasString(message, "pseudo") || !hasString(message, "password")) {
        sendError(Type::Login, ErrorCode::BadFormat);
        return;
    }
    const std::optional<QString> pseudo =
        m_server->auth().checkLogin(message.value("pseudo").toString(),
                                    message.value("password").toString());
    if (!pseudo) {
        sendError(Type::Login, ErrorCode::BadCredentials);
        return;
    }
    // Vérifié après le mot de passe : on ne révèle pas qui est en ligne
    // à quelqu'un qui ne connaît pas le mot de passe.
    if (!m_server->setOnline(this, *pseudo)) {
        sendError(Type::Login, ErrorCode::AlreadyConnected);
        return;
    }
    m_pseudo = *pseudo;
    m_authenticated = true;
    qInfo().noquote() << m_pseudo << "connecté depuis" << peerAddress();
    send(okReply(Type::Login));
}

void ClientSession::sendError(const QString &request, const QString &code)
{
    send(errorReply(request, code));
}

void ClientSession::close()
{
    if (m_closing)
        return;
    m_closing = true;
    // Envoie ce qui reste en attente puis ferme ; "disconnected" suivra.
    m_socket->disconnectFromHost();
}

void ClientSession::onDisconnected()
{
    m_closing = true;
    if (m_closedEmitted)
        return;
    m_closedEmitted = true;
    emit closed(this);
}

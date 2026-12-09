#include "ClientSession.h"

#include <QTcpSocket>

#include <QDateTime>

#include "AuthService.h"
#include "ChatServer.h"
#include "Protocol.h"
#include "RoomManager.h"
#include "Validation.h"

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

    if (type == Type::Search)
        handleSearch(message);
    else if (type == Type::AddContact)
        handleAddContact(message);
    else if (type == Type::Contacts)
        sendContactList();
    else if (type == Type::PrivateMsg)
        handlePrivateMessage(message);
    else if (type == Type::History)
        handleHistory(message);
    else if (type == Type::Join)
        handleJoin(message);
    else if (type == Type::Leave)
        handleLeave(message);
    else if (type == Type::RoomMsg)
        handleRoomMessage(message);
    else
        sendError(type, ErrorCode::BadFormat); // type inconnu
}

QString ClientSession::readRoom(const QJsonObject &message, const QString &request)
{
    if (!hasString(message, "room")) {
        sendError(request, ErrorCode::BadFormat);
        return QString();
    }
    const QString room = message.value("room").toString();
    if (!Validation::isValidRoomName(room)) {
        sendError(request, ErrorCode::InvalidRoom);
        return QString();
    }
    return Validation::normalizeRoomName(room); // "Reseau" et "reseau" : même salon
}

void ClientSession::handleJoin(const QJsonObject &message)
{
    const QString room = readRoom(message, Type::Join);
    if (room.isEmpty())
        return;
    RoomManager &rooms = m_server->rooms();
    if (!rooms.join(room, m_pseudo)) {
        // Déjà membre : on lui renvoie l'état du salon, sans prévenir les autres.
        send(joinEvent(room, m_pseudo, rooms.members(room)));
        return;
    }
    qInfo().noquote() << m_pseudo << "rejoint le salon" << room;
    // Tous les membres, y compris celui qui entre, reçoivent la liste à jour.
    m_server->sendToRoom(room, joinEvent(room, m_pseudo, rooms.members(room)));
}

void ClientSession::handleLeave(const QJsonObject &message)
{
    const QString room = readRoom(message, Type::Leave);
    if (room.isEmpty())
        return;
    RoomManager &rooms = m_server->rooms();
    if (!rooms.isMember(room, m_pseudo)) {
        sendError(Type::Leave, ErrorCode::NotInRoom);
        return;
    }
    // Prévenir avant de retirer : celui qui part reçoit aussi la confirmation.
    m_server->sendToRoom(room, leaveEvent(room, m_pseudo));
    rooms.leave(room, m_pseudo);
    qInfo().noquote() << m_pseudo << "quitte le salon" << room;
}

void ClientSession::handleRoomMessage(const QJsonObject &message)
{
    const QString room = readRoom(message, Type::RoomMsg);
    if (room.isEmpty())
        return;
    if (!hasString(message, "text")) {
        sendError(Type::RoomMsg, ErrorCode::BadFormat);
        return;
    }
    const QString text = message.value("text").toString();
    if (!Validation::isValidMessage(text)) {
        sendError(Type::RoomMsg, ErrorCode::InvalidMessage);
        return;
    }
    if (!m_server->rooms().isMember(room, m_pseudo)) {
        sendError(Type::RoomMsg, ErrorCode::NotInRoom);
        return;
    }
    // Comme pour un message privé : expéditeur et heure fixés par le serveur.
    // L'expéditeur, membre du salon, reçoit lui aussi le message (sa bulle).
    m_server->sendToRoom(room, roomMessageEvent(room, m_pseudo, text,
                                                QDateTime::currentDateTimeUtc()));
}

void ClientSession::handlePrivateMessage(const QJsonObject &message)
{
    if (!hasString(message, "to") || !hasString(message, "text")) {
        sendError(Type::PrivateMsg, ErrorCode::BadFormat);
        return;
    }
    const QString to = message.value("to").toString();
    const QString text = message.value("text").toString();
    if (!Validation::isValidMessage(text)) {
        sendError(Type::PrivateMsg, ErrorCode::InvalidMessage);
        return;
    }

    ClientSession *recipient = m_server->sessionFor(to);
    if (!recipient) {
        // Hors ligne ou inexistant : on regarde la base pour donner la bonne raison.
        const bool exists = Validation::isValidPseudo(to) && m_server->auth().userExists(to);
        sendError(Type::PrivateMsg, exists ? ErrorCode::UserOffline : ErrorCode::UserNotFound);
        return;
    }

    // Le serveur fixe l'expéditeur (jamais un "from" fourni par le client)
    // et l'heure, en UTC. Les pseudos sont ceux des sessions, casse d'origine.
    const QDateTime now = QDateTime::currentDateTimeUtc();
    const QJsonObject event = privateMessageEvent(m_pseudo, recipient->pseudo(), text, now);
    recipient->send(event);
    if (recipient != this)
        send(event); // renvoyé à l'expéditeur : sa bulle s'affiche à cette réception
    // Enregistré seulement une fois délivré (F8) : l'historique ne contient
    // que des messages réellement reçus.
    m_server->history().record(m_pseudo, recipient->pseudo(), text, now);
}

void ClientSession::handleHistory(const QJsonObject &message)
{
    if (!hasString(message, "with")) {
        sendError(Type::History, ErrorCode::BadFormat);
        return;
    }
    // On demande toujours l'historique de la personne connectée (m_pseudo) :
    // impossible de lire la conversation de deux autres utilisateurs.
    const HistoryService::Result result =
        m_server->history().conversation(m_pseudo, message.value("with").toString());
    if (!result.error.isEmpty()) {
        sendError(Type::History, result.error);
        return;
    }
    send(historyReply(result.with, result.messages));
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
    send(loginOkReply(m_pseudo));
    // Comme sur la figure 4 : liste des contacts avec leur statut, puis
    // annonce « en ligne » à ceux qui ont ce compte dans leurs contacts.
    sendContactList();
    m_server->notifyStatus(m_pseudo, true);
}

void ClientSession::handleSearch(const QJsonObject &message)
{
    if (!hasString(message, "query")) {
        sendError(Type::Search, ErrorCode::BadFormat);
        return;
    }
    send(searchResult(m_server->contacts().search(message.value("query").toString(), m_pseudo)));
}

void ClientSession::handleAddContact(const QJsonObject &message)
{
    if (!hasString(message, "pseudo")) {
        sendError(Type::AddContact, ErrorCode::BadFormat);
        return;
    }
    const QString error = m_server->contacts().add(m_pseudo, message.value("pseudo").toString());
    if (!error.isEmpty()) {
        sendError(Type::AddContact, error);
        return;
    }
    send(okReply(Type::AddContact));
    sendContactList(); // le client reçoit la liste à jour, avec le statut du nouveau contact
}

void ClientSession::sendContactList()
{
    send(contactList(m_server->contactListFor(m_pseudo)));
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

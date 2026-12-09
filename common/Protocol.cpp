#include "Protocol.h"

#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonParseError>

namespace Protocol {

QString applicationName()
{
    return QStringLiteral("ESAIP Connect");
}

QString errorMessage(const QString &code)
{
    static const QHash<QString, QString> messages = {
        {ErrorCode::BadFormat, QStringLiteral("Requête mal formée")},
        {ErrorCode::NotAuthenticated, QStringLiteral("Vous devez d'abord vous connecter")},
        {ErrorCode::InvalidPseudo, QStringLiteral("Pseudo invalide (3 à 20 caractères : lettres, chiffres, _ ou -)")},
        {ErrorCode::WeakPassword, QStringLiteral("Mot de passe trop court (8 caractères minimum)")},
        {ErrorCode::PseudoTaken, QStringLiteral("Ce pseudo est déjà utilisé")},
        {ErrorCode::BadCredentials, QStringLiteral("Identifiants incorrects")},
        {ErrorCode::AlreadyConnected, QStringLiteral("Ce compte est déjà connecté")},
        {ErrorCode::UserNotFound, QStringLiteral("Utilisateur introuvable")},
        {ErrorCode::UserOffline, QStringLiteral("Cet utilisateur est hors ligne")},
        {ErrorCode::ContactExists, QStringLiteral("Ce contact est déjà dans votre liste")},
        {ErrorCode::SelfContact, QStringLiteral("Vous ne pouvez pas vous ajouter vous-même")},
        {ErrorCode::InvalidRoom, QStringLiteral("Nom de salon invalide (2 à 30 caractères : lettres, chiffres, _ ou -)")},
        {ErrorCode::NotInRoom, QStringLiteral("Vous n'êtes pas membre de ce salon")},
        {ErrorCode::InvalidMessage, QStringLiteral("Message vide ou trop long (2 000 caractères maximum)")},
    };
    return messages.value(code, QStringLiteral("Erreur inconnue"));
}

QByteArray encode(const QJsonObject &message)
{
    return QJsonDocument(message).toJson(QJsonDocument::Compact) + '\n';
}

std::optional<QJsonObject> decode(const QByteArray &line)
{
    QJsonParseError error;
    const QJsonDocument document = QJsonDocument::fromJson(line, &error);
    if (error.error != QJsonParseError::NoError || !document.isObject())
        return std::nullopt;

    const QJsonObject message = document.object();
    if (!hasString(message, QStringLiteral("type")))
        return std::nullopt;
    return message;
}

bool hasString(const QJsonObject &message, const QString &key)
{
    return message.value(key).isString();
}

QString formatTime(const QDateTime &time)
{
    // Qt::ISODate sur une heure UTC produit le suffixe "Z" et omet les millisecondes.
    return time.toUTC().toString(Qt::ISODate);
}

QDateTime parseTime(const QString &text)
{
    return QDateTime::fromString(text, Qt::ISODate);
}

// --- Client vers serveur ---

QJsonObject registerRequest(const QString &pseudo, const QString &password)
{
    return {{"type", Type::Register}, {"pseudo", pseudo}, {"password", password}};
}

QJsonObject loginRequest(const QString &pseudo, const QString &password)
{
    return {{"type", Type::Login}, {"pseudo", pseudo}, {"password", password}};
}

QJsonObject searchRequest(const QString &query)
{
    return {{"type", Type::Search}, {"query", query}};
}

QJsonObject addContactRequest(const QString &pseudo)
{
    return {{"type", Type::AddContact}, {"pseudo", pseudo}};
}

QJsonObject contactsRequest()
{
    return {{"type", Type::Contacts}};
}

QJsonObject privateMessageRequest(const QString &to, const QString &text)
{
    return {{"type", Type::PrivateMsg}, {"to", to}, {"text", text}};
}

QJsonObject joinRequest(const QString &room)
{
    return {{"type", Type::Join}, {"room", room}};
}

QJsonObject leaveRequest(const QString &room)
{
    return {{"type", Type::Leave}, {"room", room}};
}

QJsonObject roomMessageRequest(const QString &room, const QString &text)
{
    return {{"type", Type::RoomMsg}, {"room", room}, {"text", text}};
}

QJsonObject quitRequest()
{
    return {{"type", Type::Quit}};
}

QJsonObject historyRequest(const QString &with)
{
    return {{"type", Type::History}, {"with", with}};
}

// --- Serveur vers client ---

QJsonObject okReply(const QString &request)
{
    return {{"type", Type::Ok}, {"request", request}};
}

QJsonObject loginOkReply(const QString &pseudo)
{
    return {{"type", Type::Ok}, {"request", Type::Login}, {"pseudo", pseudo}};
}

QJsonObject errorReply(const QString &request, const QString &code)
{
    return {{"type", Type::Error},
            {"request", request},
            {"code", code},
            {"message", errorMessage(code)}};
}

QJsonObject searchResult(const QStringList &users)
{
    return {{"type", Type::SearchResult}, {"users", QJsonArray::fromStringList(users)}};
}

QJsonObject contactList(const QList<ContactInfo> &contacts)
{
    QJsonArray list;
    for (const ContactInfo &contact : contacts)
        list.append(QJsonObject{{"pseudo", contact.pseudo}, {"online", contact.online}});
    return {{"type", Type::Contacts}, {"list", list}};
}

QJsonObject statusEvent(const QString &pseudo, bool online)
{
    return {{"type", Type::Status}, {"pseudo", pseudo}, {"online", online}};
}

QJsonObject privateMessageEvent(const QString &from, const QString &to,
                                const QString &text, const QDateTime &time)
{
    return {{"type", Type::PrivateMsg},
            {"from", from},
            {"to", to},
            {"text", text},
            {"time", formatTime(time)}};
}

QJsonObject joinEvent(const QString &room, const QString &pseudo, const QStringList &members)
{
    return {{"type", Type::Join},
            {"room", room},
            {"pseudo", pseudo},
            {"members", QJsonArray::fromStringList(members)}};
}

QJsonObject leaveEvent(const QString &room, const QString &pseudo)
{
    return {{"type", Type::Leave}, {"room", room}, {"pseudo", pseudo}};
}

QJsonObject roomMessageEvent(const QString &room, const QString &from,
                             const QString &text, const QDateTime &time)
{
    return {{"type", Type::RoomMsg},
            {"room", room},
            {"from", from},
            {"text", text},
            {"time", formatTime(time)}};
}

QJsonObject historyReply(const QString &with, const QList<HistoryMessage> &messages)
{
    QJsonArray list;
    for (const HistoryMessage &m : messages) {
        list.append(QJsonObject{{"from", m.from},
                                {"to", m.to},
                                {"text", m.text},
                                {"time", formatTime(m.time)}});
    }
    return {{"type", Type::History}, {"with", with}, {"messages", list}};
}

// --- Lecture des listes reçues ---

QStringList toStringList(const QJsonValue &array)
{
    QStringList result;
    for (const QJsonValue &value : array.toArray()) {
        if (value.isString())
            result.append(value.toString());
    }
    return result;
}

QList<ContactInfo> parseContactList(const QJsonObject &message)
{
    QList<ContactInfo> contacts;
    for (const QJsonValue &value : message.value("list").toArray()) {
        const QJsonObject item = value.toObject();
        if (hasString(item, "pseudo"))
            contacts.append({item.value("pseudo").toString(), item.value("online").toBool()});
    }
    return contacts;
}

QList<HistoryMessage> parseHistory(const QJsonObject &message)
{
    QList<HistoryMessage> messages;
    for (const QJsonValue &value : message.value("messages").toArray()) {
        const QJsonObject item = value.toObject();
        if (!hasString(item, "from") || !hasString(item, "to") || !hasString(item, "text"))
            continue;
        QDateTime time = parseTime(item.value("time").toString());
        if (!time.isValid())
            time = QDateTime::currentDateTimeUtc();
        messages.append({item.value("from").toString(), item.value("to").toString(),
                         item.value("text").toString(), time});
    }
    return messages;
}

} // namespace Protocol

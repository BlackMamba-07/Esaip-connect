#pragma once

#include <QByteArray>
#include <QDateTime>
#include <QJsonObject>
#include <QJsonValue>
#include <QList>
#include <QMetaType>
#include <QString>
#include <QStringList>
#include <QtGlobal>

#include <optional>

// Protocole partagé par le client et le serveur.
// Chaque message est un objet JSON compact en UTF-8, terminé par '\n'.
// Toutes les fabriques de messages sont ici : le client et le serveur
// ne peuvent donc pas diverger sur le nom d'un champ.
namespace Protocol {

constexpr quint16 DefaultPort = 5050;

// Au-delà de cette taille, une ligne est considérée comme malveillante
// et le serveur ferme la connexion.
constexpr int MaxLineSize = 16 * 1024;

constexpr int MaxSearchResults = 20;

// Nombre de messages renvoyés au plus par une demande d'historique (F8).
constexpr int MaxHistoryMessages = 50;

QString applicationName();

// Valeurs possibles du champ "type".
namespace Type {
inline const QString Register = QStringLiteral("register");
inline const QString Login = QStringLiteral("login");
inline const QString Search = QStringLiteral("search");
inline const QString SearchResult = QStringLiteral("search_result");
inline const QString AddContact = QStringLiteral("add_contact");
inline const QString Contacts = QStringLiteral("contacts");
inline const QString Status = QStringLiteral("status");
inline const QString PrivateMsg = QStringLiteral("private_msg");
inline const QString Join = QStringLiteral("join");
inline const QString Leave = QStringLiteral("leave");
inline const QString RoomMsg = QStringLiteral("room_msg");
inline const QString History = QStringLiteral("history");
inline const QString Quit = QStringLiteral("quit");
inline const QString Ok = QStringLiteral("ok");
inline const QString Error = QStringLiteral("error");
} // namespace Type

// Codes d'erreur renvoyés dans {"type":"error", "code": ...}.
namespace ErrorCode {
inline const QString BadFormat = QStringLiteral("BAD_FORMAT");
inline const QString NotAuthenticated = QStringLiteral("NOT_AUTHENTICATED");
inline const QString InvalidPseudo = QStringLiteral("INVALID_PSEUDO");
inline const QString WeakPassword = QStringLiteral("WEAK_PASSWORD");
inline const QString PseudoTaken = QStringLiteral("PSEUDO_TAKEN");
inline const QString BadCredentials = QStringLiteral("BAD_CREDENTIALS");
inline const QString AlreadyConnected = QStringLiteral("ALREADY_CONNECTED");
inline const QString UserNotFound = QStringLiteral("USER_NOT_FOUND");
inline const QString UserOffline = QStringLiteral("USER_OFFLINE");
inline const QString ContactExists = QStringLiteral("CONTACT_EXISTS");
inline const QString SelfContact = QStringLiteral("SELF_CONTACT");
inline const QString InvalidRoom = QStringLiteral("INVALID_ROOM");
inline const QString NotInRoom = QStringLiteral("NOT_IN_ROOM");
inline const QString InvalidMessage = QStringLiteral("INVALID_MESSAGE");
} // namespace ErrorCode

// Message en français affiché à l'utilisateur pour un code d'erreur.
QString errorMessage(const QString &code);

// --- Encodage / décodage d'une ligne ---

// Objet JSON -> ligne compacte terminée par '\n'.
// Un '\n' contenu dans un texte est échappé par JSON ("\\n") :
// il ne peut donc jamais couper le message en deux lignes.
QByteArray encode(const QJsonObject &message);

// Ligne (sans '\n') -> objet JSON. Renvoie std::nullopt si la ligne n'est
// pas un objet JSON valide possédant un champ "type" de type chaîne.
std::optional<QJsonObject> decode(const QByteArray &line);

// Vrai si le champ existe et contient une chaîne.
bool hasString(const QJsonObject &message, const QString &key);

// Heure UTC au format ISO 8601, par exemple "2026-12-02T14:05:00Z".
QString formatTime(const QDateTime &time);
QDateTime parseTime(const QString &text);

// --- Messages du client vers le serveur ---
QJsonObject registerRequest(const QString &pseudo, const QString &password);
QJsonObject loginRequest(const QString &pseudo, const QString &password);
QJsonObject searchRequest(const QString &query);
QJsonObject addContactRequest(const QString &pseudo);
QJsonObject contactsRequest();
QJsonObject privateMessageRequest(const QString &to, const QString &text);
QJsonObject joinRequest(const QString &room);
QJsonObject leaveRequest(const QString &room);
QJsonObject roomMessageRequest(const QString &room, const QString &text);
QJsonObject quitRequest();
QJsonObject historyRequest(const QString &with);

// --- Messages du serveur vers le client ---
struct ContactInfo
{
    QString pseudo;
    bool online = false;
};

// Un message privé de l'historique (F8).
struct HistoryMessage
{
    QString from;
    QString to;
    QString text;
    QDateTime time; // UTC
};

QJsonObject okReply(const QString &request);
// Réponse à un login réussi : porte le pseudo tel qu'enregistré (casse
// d'origine), car on peut se connecter en tapant « ALICE » pour « alice ».
QJsonObject loginOkReply(const QString &pseudo);
QJsonObject errorReply(const QString &request, const QString &code);
QJsonObject searchResult(const QStringList &users);
QJsonObject contactList(const QList<ContactInfo> &contacts);
QJsonObject statusEvent(const QString &pseudo, bool online);
QJsonObject privateMessageEvent(const QString &from, const QString &to,
                                const QString &text, const QDateTime &time);
QJsonObject joinEvent(const QString &room, const QString &pseudo, const QStringList &members);
QJsonObject leaveEvent(const QString &room, const QString &pseudo);
QJsonObject roomMessageEvent(const QString &room, const QString &from,
                             const QString &text, const QDateTime &time);
// with : l'autre personne ; messages du plus ancien au plus récent.
QJsonObject historyReply(const QString &with, const QList<HistoryMessage> &messages);

// --- Lecture des listes reçues ---

// Tableau JSON de chaînes -> QStringList (les éléments non textuels sont ignorés).
QStringList toStringList(const QJsonValue &array);

// Champ "list" d'un message {"type":"contacts"}.
QList<ContactInfo> parseContactList(const QJsonObject &message);

// Champ "messages" d'un message {"type":"history"} ; les éléments
// incomplets sont ignorés, une heure illisible est remplacée par "maintenant".
QList<HistoryMessage> parseHistory(const QJsonObject &message);

} // namespace Protocol

// Permet de transporter une liste de contacts dans un signal Qt.
Q_DECLARE_METATYPE(Protocol::ContactInfo)
Q_DECLARE_METATYPE(Protocol::HistoryMessage)

#pragma once

#include <QDateTime>
#include <QHash>
#include <QList>
#include <QMetaType>
#include <QObject>
#include <QSet>
#include <QString>

#include "Protocol.h"

struct ChatMessage
{
    QString from;
    QString text;
    QDateTime time; // UTC, converti en heure locale à l'affichage
    bool outgoing = false;
};
Q_DECLARE_METATYPE(ChatMessage)

// Mémoire des conversations pendant la session : messages reçus et envoyés,
// conversation ouverte et compteur de messages non lus (F7).
// Ce n'est pas un widget : la fenêtre ne fait qu'afficher ce qu'il contient.
class ConversationStore : public QObject
{
    Q_OBJECT

public:
    explicit ConversationStore(QObject *parent = nullptr);

    // Nouvelle session : tout est effacé.
    void reset(const QString &self);

    // Range un message privé dans la conversation avec l'autre personne
    // et renvoie l'identifiant de cette conversation.
    QString addPrivateMessage(const QString &from, const QString &to,
                              const QString &text, const QDateTime &time);

    // Range un message de salon dans la conversation "#salon".
    QString addRoomMessage(const QString &room, const QString &from,
                           const QString &text, const QDateTime &time);

    // Historique reçu du serveur (F8) : il remplace les messages de la
    // conversation, car il contient déjà ceux reçus pendant la session
    // (le serveur enregistre chaque message délivré). Ne change pas les non-lus.
    void setHistory(const QString &with, const QList<Protocol::HistoryMessage> &messages);

    // Vrai la première fois pour une conversation, puis faux : l'historique
    // n'est demandé qu'une fois par session.
    bool takeHistoryRequest(const QString &conversation);

    // Oublie une conversation (salon quitté).
    void forget(const QString &conversation);

    QList<ChatMessage> messages(const QString &conversation) const;
    QString lastMessage(const QString &conversation) const;
    int unreadCount(const QString &conversation) const;

    // Ouvrir une conversation remet son compteur de non-lus à zéro.
    void setActive(const QString &conversation);
    QString active() const;

    // Identifiant d'une conversation : son nom en minuscules, car pseudos et
    // salons sont uniques sans tenir compte de la casse. Un salon s'écrit
    // "#reseau" : '#' est interdit dans un pseudo, aucune confusion possible.
    static QString keyFor(const QString &name);
    static QString roomName(const QString &room);

signals:
    // name : pseudo de l'autre personne, ou "#salon".
    void messageAdded(const QString &conversation, const QString &name, const ChatMessage &message);
    void unreadChanged(const QString &conversation, int count);
    // Les messages de la conversation ont été remplacés par l'historique.
    void historyLoaded(const QString &conversation, const QString &name);

private:
    QString store(const QString &name, const ChatMessage &message);

    struct Conversation
    {
        QList<ChatMessage> messages;
        int unread = 0;
    };

    QString m_self;
    QString m_active;
    QHash<QString, Conversation> m_conversations;
    QSet<QString> m_historyRequested;
};

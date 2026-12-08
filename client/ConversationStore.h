#pragma once

#include <QDateTime>
#include <QHash>
#include <QList>
#include <QMetaType>
#include <QObject>
#include <QString>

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

    QList<ChatMessage> messages(const QString &conversation) const;
    QString lastMessage(const QString &conversation) const;
    int unreadCount(const QString &conversation) const;

    // Ouvrir une conversation remet son compteur de non-lus à zéro.
    void setActive(const QString &conversation);
    QString active() const;

    // Identifiant d'une conversation privée : pseudo en minuscules,
    // car les pseudos sont uniques sans tenir compte de la casse.
    static QString keyFor(const QString &pseudo);

signals:
    // name : pseudo de l'autre personne, tel qu'envoyé par le serveur.
    void messageAdded(const QString &conversation, const QString &name, const ChatMessage &message);
    void unreadChanged(const QString &conversation, int count);

private:
    struct Conversation
    {
        QList<ChatMessage> messages;
        int unread = 0;
    };

    QString m_self;
    QString m_active;
    QHash<QString, Conversation> m_conversations;
};

#include "ConversationStore.h"

ConversationStore::ConversationStore(QObject *parent)
    : QObject(parent)
{
}

void ConversationStore::reset(const QString &self)
{
    m_self = self;
    m_active.clear();
    m_conversations.clear();
}

QString ConversationStore::addPrivateMessage(const QString &from, const QString &to,
                                             const QString &text, const QDateTime &time)
{
    const bool outgoing = from.compare(m_self, Qt::CaseInsensitive) == 0;
    const QString other = outgoing ? to : from;
    const QString key = keyFor(other);

    Conversation &conversation = m_conversations[key];
    const ChatMessage message{from, text, time, outgoing};
    conversation.messages.append(message);
    emit messageAdded(key, other, message);

    // Non lu seulement s'il vient de l'autre et que la conversation n'est pas ouverte.
    if (!outgoing && key != m_active) {
        ++conversation.unread;
        emit unreadChanged(key, conversation.unread);
    }
    return key;
}

QList<ChatMessage> ConversationStore::messages(const QString &conversation) const
{
    return m_conversations.value(conversation).messages;
}

QString ConversationStore::lastMessage(const QString &conversation) const
{
    const QList<ChatMessage> list = messages(conversation);
    return list.isEmpty() ? QString() : list.last().text;
}

int ConversationStore::unreadCount(const QString &conversation) const
{
    return m_conversations.value(conversation).unread;
}

void ConversationStore::setActive(const QString &conversation)
{
    m_active = conversation;
    auto it = m_conversations.find(conversation);
    if (it != m_conversations.end() && it->unread != 0) {
        it->unread = 0;
        emit unreadChanged(conversation, 0);
    }
}

QString ConversationStore::active() const
{
    return m_active;
}

QString ConversationStore::keyFor(const QString &pseudo)
{
    return pseudo.toLower();
}

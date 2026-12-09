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
    m_historyRequested.clear();
}

void ConversationStore::setHistory(const QString &with,
                                   const QList<Protocol::HistoryMessage> &messages)
{
    const QString key = keyFor(with);
    QList<ChatMessage> list;
    for (const Protocol::HistoryMessage &m : messages) {
        const bool outgoing = m.from.compare(m_self, Qt::CaseInsensitive) == 0;
        list.append({m.from, m.text, m.time, outgoing});
    }
    m_conversations[key].messages = list;
    emit historyLoaded(key, with);
}

bool ConversationStore::takeHistoryRequest(const QString &conversation)
{
    if (m_historyRequested.contains(conversation))
        return false;
    m_historyRequested.insert(conversation);
    return true;
}

QString ConversationStore::addPrivateMessage(const QString &from, const QString &to,
                                             const QString &text, const QDateTime &time)
{
    const bool outgoing = from.compare(m_self, Qt::CaseInsensitive) == 0;
    return store(outgoing ? to : from, ChatMessage{from, text, time, outgoing});
}

QString ConversationStore::addRoomMessage(const QString &room, const QString &from,
                                          const QString &text, const QDateTime &time)
{
    const bool outgoing = from.compare(m_self, Qt::CaseInsensitive) == 0;
    return store(roomName(room), ChatMessage{from, text, time, outgoing});
}

void ConversationStore::forget(const QString &conversation)
{
    m_conversations.remove(conversation);
    if (m_active == conversation)
        m_active.clear();
}

QString ConversationStore::store(const QString &name, const ChatMessage &message)
{
    const QString key = keyFor(name);
    Conversation &conversation = m_conversations[key];
    conversation.messages.append(message);
    emit messageAdded(key, name, message);

    // Non lu seulement s'il vient de l'autre et que la conversation n'est pas ouverte.
    if (!message.outgoing && key != m_active) {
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

QString ConversationStore::keyFor(const QString &name)
{
    return name.toLower();
}

QString ConversationStore::roomName(const QString &room)
{
    return QLatin1Char('#') + room;
}

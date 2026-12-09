#include "HistoryService.h"

#include <QDebug>

#include "Database.h"
#include "Validation.h"

HistoryService::HistoryService(Database &database)
    : m_database(database)
{
}

void HistoryService::record(const QString &from, const QString &to, const QString &text,
                            const QDateTime &time)
{
    const auto sender = m_database.findUser(from);
    const auto recipient = m_database.findUser(to);
    if (!sender || !recipient || !m_database.insertMessage(sender->id, recipient->id, text, time)) {
        // Le message a déjà été délivré : on le signale sans bloquer la discussion.
        qWarning().noquote() << "Historique : message non enregistré :" << m_database.lastError();
    }
}

HistoryService::Result HistoryService::conversation(const QString &owner, const QString &other)
{
    Result result;
    if (!Validation::isValidPseudo(other)) {
        result.error = Protocol::ErrorCode::InvalidPseudo;
        return result;
    }
    const auto self = m_database.findUser(owner);
    const auto peer = m_database.findUser(other);
    if (!self || !peer) {
        result.error = Protocol::ErrorCode::UserNotFound;
        return result;
    }
    result.with = peer->pseudo;
    for (const Database::MessageRecord &m :
         m_database.messagesBetween(self->id, peer->id, Protocol::MaxHistoryMessages))
        result.messages.append({m.from, m.to, m.text, m.time});
    return result;
}

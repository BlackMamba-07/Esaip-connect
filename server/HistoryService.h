#pragma once

#include <QDateTime>
#include <QList>
#include <QString>

#include "Protocol.h"

class Database;

// Historique des messages privés (F8) : enregistrement de chaque message
// délivré et relecture des derniers messages d'une conversation.
// Ne connaît rien du réseau : renvoie des codes d'erreur du protocole.
class HistoryService
{
public:
    explicit HistoryService(Database &database);

    // Enregistre un message privé (pseudos tels que dans les sessions).
    void record(const QString &from, const QString &to, const QString &text,
                const QDateTime &time);

    struct Result
    {
        QString error; // vide si tout va bien, sinon INVALID_PSEUDO ou USER_NOT_FOUND
        QString with;  // pseudo de l'autre personne, casse d'origine
        QList<Protocol::HistoryMessage> messages;
    };

    // Derniers messages entre owner (l'utilisateur connecté) et other.
    // owner est toujours l'un des deux : on ne lit que ses propres conversations.
    Result conversation(const QString &owner, const QString &other);

private:
    Database &m_database;
};

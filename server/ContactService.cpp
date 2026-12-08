#include "ContactService.h"

#include "Database.h"
#include "Protocol.h"
#include "Validation.h"

ContactService::ContactService(Database &database)
    : m_database(database)
{
}

QStringList ContactService::search(const QString &text, const QString &requester)
{
    const QString query = text.trimmed();
    // Aucun pseudo ne dépasse 20 caractères : inutile d'interroger la base.
    if (query.isEmpty() || query.size() > Validation::PseudoMaxLength)
        return {};
    return m_database.searchUsers(query, requester, Protocol::MaxSearchResults);
}

QString ContactService::add(const QString &owner, const QString &contact)
{
    if (!Validation::isValidPseudo(contact))
        return Protocol::ErrorCode::InvalidPseudo;

    const auto ownerRecord = m_database.findUser(owner);
    const auto contactRecord = m_database.findUser(contact);
    if (!ownerRecord || !contactRecord)
        return Protocol::ErrorCode::UserNotFound;
    if (ownerRecord->id == contactRecord->id)
        return Protocol::ErrorCode::SelfContact;
    if (m_database.contactExists(ownerRecord->id, contactRecord->id))
        return Protocol::ErrorCode::ContactExists;
    if (!m_database.insertContact(ownerRecord->id, contactRecord->id))
        return Protocol::ErrorCode::ContactExists; // seule cause possible : la clé primaire
    return QString();
}

QStringList ContactService::list(const QString &owner)
{
    const auto user = m_database.findUser(owner);
    return user ? m_database.contactsOf(user->id) : QStringList();
}

QStringList ContactService::watchers(const QString &pseudo)
{
    const auto user = m_database.findUser(pseudo);
    return user ? m_database.watchersOf(user->id) : QStringList();
}

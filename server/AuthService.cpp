#include "AuthService.h"

#include "Database.h"
#include "PasswordHasher.h"
#include "Protocol.h"
#include "Validation.h"

AuthService::AuthService(Database &database)
    : m_database(database)
{
}

QString AuthService::registerUser(const QString &pseudo, const QString &password)
{
    if (!Validation::isValidPseudo(pseudo))
        return Protocol::ErrorCode::InvalidPseudo;
    if (!Validation::isValidPassword(password))
        return Protocol::ErrorCode::WeakPassword;
    if (m_database.findUser(pseudo))
        return Protocol::ErrorCode::PseudoTaken;

    const QByteArray salt = PasswordHasher::makeSalt();
    const QByteArray hash = PasswordHasher::derive(password, salt);
    // Le serveur traite une requête à la fois : entre findUser() et ici,
    // personne n'a pu prendre le pseudo. Un échec ne peut venir que de la
    // contrainte UNIQUE, on le signale donc comme pseudo déjà pris.
    if (!m_database.insertUser(pseudo, salt, hash))
        return Protocol::ErrorCode::PseudoTaken;
    return QString();
}

std::optional<QString> AuthService::checkLogin(const QString &pseudo, const QString &password)
{
    if (!Validation::isValidPseudo(pseudo) || password.isEmpty())
        return std::nullopt;

    const std::optional<Database::UserRecord> user = m_database.findUser(pseudo);
    if (!user || !PasswordHasher::verify(password, user->salt, user->passwordHash))
        return std::nullopt;
    return user->pseudo;
}

bool AuthService::userExists(const QString &pseudo)
{
    return m_database.findUser(pseudo).has_value();
}

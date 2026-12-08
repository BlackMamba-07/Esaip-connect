#pragma once

#include <QString>

#include <optional>

class Database;

// Inscription et vérification des identifiants.
// Ne connaît rien du réseau : renvoie des codes d'erreur du protocole.
class AuthService
{
public:
    explicit AuthService(Database &database);

    // Chaîne vide si l'inscription réussit, sinon le code d'erreur
    // (INVALID_PSEUDO, WEAK_PASSWORD ou PSEUDO_TAKEN).
    QString registerUser(const QString &pseudo, const QString &password);

    // Le pseudo tel qu'enregistré (casse d'origine) si les identifiants sont
    // bons, rien sinon. On ne dit pas si c'est le pseudo ou le mot de passe
    // qui est faux, pour ne pas aider un attaquant.
    std::optional<QString> checkLogin(const QString &pseudo, const QString &password);

    bool userExists(const QString &pseudo);

private:
    Database &m_database;
};

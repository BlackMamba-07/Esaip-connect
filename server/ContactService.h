#pragma once

#include <QString>
#include <QStringList>

class Database;

// Recherche d'utilisateurs et gestion des contacts.
// Un contact est une relation à sens unique : si alice ajoute bob,
// alice voit le statut de bob, mais pas l'inverse.
class ContactService
{
public:
    explicit ContactService(Database &database);

    // Au plus 20 pseudos contenant le texte, sans le demandeur lui-même.
    QStringList search(const QString &text, const QString &requester);

    // Chaîne vide si l'ajout réussit, sinon le code d'erreur
    // (INVALID_PSEUDO, USER_NOT_FOUND, SELF_CONTACT ou CONTACT_EXISTS).
    QString add(const QString &owner, const QString &contact);

    QStringList list(const QString &owner);

    // Ceux qui ont ce pseudo dans leurs contacts.
    QStringList watchers(const QString &pseudo);

private:
    Database &m_database;
};

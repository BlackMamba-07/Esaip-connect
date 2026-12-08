#pragma once

#include <QByteArray>
#include <QSqlDatabase>
#include <QString>
#include <QStringList>

class QSqlQuery;

#include <optional>

// Accès à la base SQLite. C'est la seule classe qui écrit du SQL,
// et uniquement avec des requêtes préparées (pas d'injection SQL possible).
class Database
{
public:
    struct UserRecord
    {
        qint64 id = 0;
        QString pseudo; // casse d'origine, telle qu'à l'inscription
        QByteArray salt;
        QByteArray passwordHash;
    };

    Database();
    ~Database();

    Database(const Database &) = delete;
    Database &operator=(const Database &) = delete;

    // Ouvre (ou crée) le fichier et crée le schéma si besoin.
    // ":memory:" donne une base temporaire en mémoire, utile pour les tests.
    bool open(const QString &path);
    QString lastError() const;

    // Faux si le pseudo existe déjà (sans tenir compte de la casse).
    bool insertUser(const QString &pseudo, const QByteArray &salt, const QByteArray &passwordHash);

    // Recherche insensible à la casse ("ALICE" trouve "alice").
    std::optional<UserRecord> findUser(const QString &pseudo);

    // Pseudos contenant le texte (casse ignorée), sauf excludePseudo, triés.
    QStringList searchUsers(const QString &text, const QString &excludePseudo, int limit);

    bool contactExists(qint64 userId, qint64 contactId);
    bool insertContact(qint64 userId, qint64 contactId);

    // Les contacts de cet utilisateur (ceux qu'il a ajoutés).
    QStringList contactsOf(qint64 userId);

    // Les utilisateurs qui ont ajouté celui-ci : ce sont eux qu'il faut
    // prévenir quand il se connecte ou se déconnecte.
    QStringList watchersOf(qint64 userId);

private:
    bool exec(const QString &sql);
    QStringList pseudoList(QSqlQuery &query);

    QString m_connectionName;
    QSqlDatabase m_db;
    QString m_lastError;
};

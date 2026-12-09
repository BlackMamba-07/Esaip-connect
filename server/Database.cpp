#include "Database.h"

#include <QDateTime>
#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>

#include "Protocol.h"

Database::Database()
{
    // Qt identifie chaque connexion par un nom : un nom unique par objet
    // permet d'ouvrir plusieurs bases indépendantes (utile dans les tests).
    static int counter = 0;
    m_connectionName = QStringLiteral("esaip-db-%1").arg(++counter);
}

Database::~Database()
{
    if (m_db.isValid()) {
        m_db.close();
        m_db = QSqlDatabase(); // plus aucune copie : on peut retirer la connexion
        QSqlDatabase::removeDatabase(m_connectionName);
    }
}

bool Database::open(const QString &path)
{
    m_db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), m_connectionName);
    m_db.setDatabaseName(path);
    if (!m_db.open()) {
        m_lastError = m_db.lastError().text();
        return false;
    }

    // SQLite n'applique les clés étrangères que si on le demande, à chaque connexion.
    return exec(QStringLiteral("PRAGMA foreign_keys = ON"))
           && exec(QStringLiteral(
               "CREATE TABLE IF NOT EXISTS users ("
               "  id INTEGER PRIMARY KEY AUTOINCREMENT,"
               "  pseudo TEXT NOT NULL UNIQUE COLLATE NOCASE,"
               "  salt BLOB NOT NULL,"
               "  password_hash BLOB NOT NULL,"
               "  created_at TEXT NOT NULL"
               ")"))
           && exec(QStringLiteral(
               "CREATE TABLE IF NOT EXISTS contacts ("
               "  user_id INTEGER NOT NULL REFERENCES users(id) ON DELETE CASCADE,"
               "  contact_id INTEGER NOT NULL REFERENCES users(id) ON DELETE CASCADE,"
               "  PRIMARY KEY (user_id, contact_id),"
               "  CHECK (user_id <> contact_id)"
               ")"))
           // Historique des messages privés (F8). Ajoutée sans risque à une
           // base existante : IF NOT EXISTS ne touche pas aux autres tables.
           && exec(QStringLiteral(
               "CREATE TABLE IF NOT EXISTS messages ("
               "  id INTEGER PRIMARY KEY AUTOINCREMENT,"
               "  sender_id INTEGER NOT NULL REFERENCES users(id) ON DELETE CASCADE,"
               "  recipient_id INTEGER NOT NULL REFERENCES users(id) ON DELETE CASCADE,"
               "  text TEXT NOT NULL,"
               "  sent_at TEXT NOT NULL"
               ")"))
           && exec(QStringLiteral(
               "CREATE INDEX IF NOT EXISTS idx_messages_pair "
               "ON messages(sender_id, recipient_id, id)"));
}

QString Database::lastError() const
{
    return m_lastError;
}

bool Database::insertUser(const QString &pseudo, const QByteArray &salt, const QByteArray &passwordHash)
{
    QSqlQuery query(m_db);
    query.prepare(QStringLiteral(
        "INSERT INTO users (pseudo, salt, password_hash, created_at) VALUES (?, ?, ?, ?)"));
    query.addBindValue(pseudo);
    query.addBindValue(salt);
    query.addBindValue(passwordHash);
    query.addBindValue(Protocol::formatTime(QDateTime::currentDateTimeUtc()));
    if (!query.exec()) {
        m_lastError = query.lastError().text();
        return false;
    }
    return true;
}

std::optional<Database::UserRecord> Database::findUser(const QString &pseudo)
{
    QSqlQuery query(m_db);
    // La colonne est déclarée COLLATE NOCASE : la comparaison ignore la casse.
    query.prepare(QStringLiteral(
        "SELECT id, pseudo, salt, password_hash FROM users WHERE pseudo = ?"));
    query.addBindValue(pseudo);
    if (!query.exec()) {
        m_lastError = query.lastError().text();
        return std::nullopt;
    }
    if (!query.next())
        return std::nullopt;

    UserRecord user;
    user.id = query.value(0).toLongLong();
    user.pseudo = query.value(1).toString();
    user.salt = query.value(2).toByteArray();
    user.passwordHash = query.value(3).toByteArray();
    return user;
}

QStringList Database::searchUsers(const QString &text, const QString &excludePseudo, int limit)
{
    // Dans un motif LIKE, % et _ sont des jokers. Le caractère _ est permis
    // dans un pseudo : on les échappe pour qu'ils soient cherchés tels quels.
    QString pattern = text;
    pattern.replace('\\', QStringLiteral("\\\\"))
        .replace('%', QStringLiteral("\\%"))
        .replace('_', QStringLiteral("\\_"));

    QSqlQuery query(m_db);
    query.prepare(QStringLiteral(
        "SELECT pseudo FROM users WHERE pseudo LIKE ? ESCAPE '\\' AND pseudo <> ? "
        "ORDER BY pseudo COLLATE NOCASE LIMIT ?"));
    query.addBindValue(QStringLiteral("%%1%").arg(pattern));
    query.addBindValue(excludePseudo);
    query.addBindValue(limit);
    if (!query.exec()) {
        m_lastError = query.lastError().text();
        return {};
    }
    return pseudoList(query);
}

bool Database::contactExists(qint64 userId, qint64 contactId)
{
    QSqlQuery query(m_db);
    query.prepare(QStringLiteral("SELECT 1 FROM contacts WHERE user_id = ? AND contact_id = ?"));
    query.addBindValue(userId);
    query.addBindValue(contactId);
    return query.exec() && query.next();
}

bool Database::insertContact(qint64 userId, qint64 contactId)
{
    QSqlQuery query(m_db);
    query.prepare(QStringLiteral("INSERT INTO contacts (user_id, contact_id) VALUES (?, ?)"));
    query.addBindValue(userId);
    query.addBindValue(contactId);
    if (!query.exec()) {
        m_lastError = query.lastError().text();
        return false;
    }
    return true;
}

QStringList Database::contactsOf(qint64 userId)
{
    QSqlQuery query(m_db);
    query.prepare(QStringLiteral(
        "SELECT u.pseudo FROM contacts c JOIN users u ON u.id = c.contact_id "
        "WHERE c.user_id = ? ORDER BY u.pseudo COLLATE NOCASE"));
    query.addBindValue(userId);
    if (!query.exec()) {
        m_lastError = query.lastError().text();
        return {};
    }
    return pseudoList(query);
}

QStringList Database::watchersOf(qint64 userId)
{
    QSqlQuery query(m_db);
    query.prepare(QStringLiteral(
        "SELECT u.pseudo FROM contacts c JOIN users u ON u.id = c.user_id "
        "WHERE c.contact_id = ? ORDER BY u.pseudo COLLATE NOCASE"));
    query.addBindValue(userId);
    if (!query.exec()) {
        m_lastError = query.lastError().text();
        return {};
    }
    return pseudoList(query);
}

bool Database::insertMessage(qint64 senderId, qint64 recipientId, const QString &text,
                             const QDateTime &time)
{
    QSqlQuery query(m_db);
    query.prepare(QStringLiteral(
        "INSERT INTO messages (sender_id, recipient_id, text, sent_at) VALUES (?, ?, ?, ?)"));
    query.addBindValue(senderId);
    query.addBindValue(recipientId);
    query.addBindValue(text);
    query.addBindValue(Protocol::formatTime(time));
    if (!query.exec()) {
        m_lastError = query.lastError().text();
        return false;
    }
    return true;
}

QList<Database::MessageRecord> Database::messagesBetween(qint64 userA, qint64 userB, int limit)
{
    // Les plus récents d'abord (ORDER BY id DESC + LIMIT), puis on inverse
    // pour les rendre dans l'ordre de lecture. L'id croît avec l'arrivée.
    QSqlQuery query(m_db);
    query.prepare(QStringLiteral(
        "SELECT s.pseudo, r.pseudo, m.text, m.sent_at FROM messages m "
        "JOIN users s ON s.id = m.sender_id JOIN users r ON r.id = m.recipient_id "
        "WHERE (m.sender_id = ? AND m.recipient_id = ?) "
        "   OR (m.sender_id = ? AND m.recipient_id = ?) "
        "ORDER BY m.id DESC LIMIT ?"));
    query.addBindValue(userA);
    query.addBindValue(userB);
    query.addBindValue(userB);
    query.addBindValue(userA);
    query.addBindValue(limit);
    if (!query.exec()) {
        m_lastError = query.lastError().text();
        return {};
    }
    QList<MessageRecord> messages;
    while (query.next()) {
        messages.prepend({query.value(0).toString(), query.value(1).toString(),
                          query.value(2).toString(), Protocol::parseTime(query.value(3).toString())});
    }
    return messages;
}

QStringList Database::pseudoList(QSqlQuery &query)
{
    QStringList pseudos;
    while (query.next())
        pseudos.append(query.value(0).toString());
    return pseudos;
}

bool Database::exec(const QString &sql)
{
    QSqlQuery query(m_db);
    if (!query.exec(sql)) {
        m_lastError = query.lastError().text();
        return false;
    }
    return true;
}

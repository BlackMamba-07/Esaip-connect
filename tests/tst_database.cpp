#include <QtTest>

#include <QSqlDatabase>
#include <QSqlQuery>
#include <QTemporaryDir>

#include "Database.h"

class TestDatabase : public QObject
{
    Q_OBJECT

private slots:
    void opensInMemory()
    {
        Database db;
        QVERIFY2(db.open(":memory:"), qPrintable(db.lastError()));
    }

    void insertAndFindUser()
    {
        Database db;
        QVERIFY(db.open(":memory:"));
        QVERIFY(db.insertUser("Alice", "sel", "empreinte"));

        const auto user = db.findUser("Alice");
        QVERIFY(user.has_value());
        QVERIFY(user->id > 0);
        QCOMPARE(user->pseudo, QStringLiteral("Alice"));
        QCOMPARE(user->salt, QByteArray("sel"));
        QCOMPARE(user->passwordHash, QByteArray("empreinte"));
    }

    void findIgnoresCase()
    {
        Database db;
        QVERIFY(db.open(":memory:"));
        QVERIFY(db.insertUser("Alice", "s", "h"));
        QVERIFY(db.findUser("alice").has_value());
        QVERIFY(db.findUser("ALICE").has_value());
        QCOMPARE(db.findUser("aLiCe")->pseudo, QStringLiteral("Alice")); // casse d'origine
    }

    void unknownUserNotFound()
    {
        Database db;
        QVERIFY(db.open(":memory:"));
        QVERIFY(!db.findUser("personne").has_value());
    }

    void duplicatePseudoRejectedWhateverTheCase()
    {
        Database db;
        QVERIFY(db.open(":memory:"));
        QVERIFY(db.insertUser("alice", "s", "h"));
        QVERIFY(!db.insertUser("alice", "s", "h"));
        QVERIFY(!db.insertUser("ALICE", "s", "h"));
    }

    // Un pseudo piégé est traité comme une simple valeur grâce aux requêtes préparées.
    void sqlInjectionIsHarmless()
    {
        Database db;
        QVERIFY(db.open(":memory:"));
        QVERIFY(db.insertUser("alice", "s", "h"));
        QVERIFY(!db.findUser("' OR '1'='1").has_value());
        QVERIFY(db.insertUser("x'); DROP TABLE users; --", "s", "h"));
        QVERIFY(db.findUser("alice").has_value()); // la table existe toujours
    }

    void dataSurvivesReopening()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath("test.db");
        {
            Database db;
            QVERIFY(db.open(path));
            QVERIFY(db.insertUser("alice", "s", "h"));
        }
        Database db;
        QVERIFY(db.open(path)); // le schéma existe déjà : CREATE TABLE IF NOT EXISTS
        QVERIFY(db.findUser("alice").has_value());
    }

    // Vérifie directement le schéma : clés étrangères actives et contraintes
    // de la table contacts (utilisée en phase 4).
    void schemaConstraints()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath("schema.db");
        {
            Database db;
            QVERIFY(db.open(path));
            QVERIFY(db.insertUser("alice", "s", "h")); // id = 1
        }
        QSqlDatabase raw = QSqlDatabase::addDatabase("QSQLITE", "raw");
        raw.setDatabaseName(path);
        QVERIFY(raw.open());
        {
            QSqlQuery q(raw);
            QVERIFY(q.exec("PRAGMA foreign_keys = ON"));
            // Contact vers un utilisateur inexistant : refusé par la clé étrangère.
            QVERIFY(!q.exec("INSERT INTO contacts (user_id, contact_id) VALUES (1, 999)"));
            // Contact vers soi-même : refusé par la contrainte CHECK.
            QVERIFY(!q.exec("INSERT INTO contacts (user_id, contact_id) VALUES (1, 1)"));
        }
        raw.close();
        raw = QSqlDatabase();
        QSqlDatabase::removeDatabase("raw");
    }

    void searchFindsSubstringIgnoringCase()
    {
        Database db;
        QVERIFY(db.open(":memory:"));
        for (const char *p : {"bob", "Boris", "alice", "jimbo", "robert"})
            QVERIFY(db.insertUser(p, "s", "h"));
        // "bo" au début, au milieu ou à la fin ; "robert" ne contient pas "bo".
        QCOMPARE(db.searchUsers("bo", "", 20), (QStringList{"bob", "Boris", "jimbo"}));
        QCOMPARE(db.searchUsers("BO", "", 20), (QStringList{"bob", "Boris", "jimbo"}));
        QCOMPARE(db.searchUsers("xyz", "", 20), QStringList{});
    }

    void searchExcludesRequesterAndRespectsLimit()
    {
        Database db;
        QVERIFY(db.open(":memory:"));
        for (int i = 0; i < 25; ++i)
            QVERIFY(db.insertUser(QStringLiteral("user%1").arg(i, 2, 10, QChar('0')), "s", "h"));
        const QStringList found = db.searchUsers("user", "USER00", 20);
        QCOMPARE(found.size(), 20);
        QVERIFY(!found.contains("user00"));
        QCOMPARE(found.first(), QStringLiteral("user01"));
    }

    // % et _ sont des jokers en SQL : ils doivent être cherchés tels quels.
    void searchTreatsWildcardsLiterally()
    {
        Database db;
        QVERIFY(db.open(":memory:"));
        QVERIFY(db.insertUser("a_b", "s", "h"));
        QVERIFY(db.insertUser("axb", "s", "h"));
        QCOMPARE(db.searchUsers("_", "", 20), QStringList{"a_b"});
        QCOMPARE(db.searchUsers("%", "", 20), QStringList{});
    }

    void contactsAndWatchers()
    {
        Database db;
        QVERIFY(db.open(":memory:"));
        QVERIFY(db.insertUser("alice", "s", "h"));
        QVERIFY(db.insertUser("bob", "s", "h"));
        QVERIFY(db.insertUser("carol", "s", "h"));
        const qint64 alice = db.findUser("alice")->id;
        const qint64 bob = db.findUser("bob")->id;
        const qint64 carol = db.findUser("carol")->id;

        QVERIFY(db.insertContact(alice, carol));
        QVERIFY(db.insertContact(alice, bob));
        QVERIFY(db.insertContact(carol, bob));
        QVERIFY(!db.insertContact(alice, bob)); // doublon refusé par la clé primaire

        QVERIFY(db.contactExists(alice, bob));
        QVERIFY(!db.contactExists(bob, alice)); // relation à sens unique
        QCOMPARE(db.contactsOf(alice), (QStringList{"bob", "carol"}));
        QCOMPARE(db.contactsOf(bob), QStringList{});
        QCOMPARE(db.watchersOf(bob), (QStringList{"alice", "carol"}));
    }

    void foreignKeysEnabledOnOurConnection()
    {
        Database db;
        QVERIFY(db.open(":memory:"));
        // Seule notre connexion est ouverte : on lit la valeur du PRAGMA dessus.
        const QStringList names = QSqlDatabase::connectionNames();
        QCOMPARE(names.size(), 1);
        QSqlQuery q(QSqlDatabase::database(names.first()));
        QVERIFY(q.exec("PRAGMA foreign_keys"));
        QVERIFY(q.next());
        QCOMPARE(q.value(0).toInt(), 1);
    }
};

QTEST_GUILESS_MAIN(TestDatabase)
#include "tst_database.moc"

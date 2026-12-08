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

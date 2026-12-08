#include <QtTest>

#include <QLoggingCategory>

#include <memory>

#include "ChatServer.h"
#include "Database.h"
#include "NetworkClient.h"
#include "Protocol.h"

using namespace Protocol;

namespace {
constexpr int TimeoutMs = 8000;
}

// NetworkClient contre un vrai ChatServer lancé dans le même programme.
class TestNetworkClient : public QObject
{
    Q_OBJECT

private:
    std::unique_ptr<Database> m_db;
    std::unique_ptr<ChatServer> m_server;

private slots:
    void initTestCase()
    {
        QLoggingCategory::setFilterRules("default.info=false");
    }

    void init()
    {
        m_db = std::make_unique<Database>();
        QVERIFY(m_db->open(":memory:"));
        m_server = std::make_unique<ChatServer>(*m_db);
        QVERIFY(m_server->start(0, QHostAddress::LocalHost));
    }

    void cleanup()
    {
        m_server.reset();
        m_db.reset();
    }

    void connectRegisterAndLogin()
    {
        NetworkClient client;
        QSignalSpy connected(&client, &NetworkClient::connected);
        QSignalSpy succeeded(&client, &NetworkClient::requestSucceeded);

        client.connectToServer("127.0.0.1", m_server->serverPort());
        QVERIFY(connected.wait(TimeoutMs));
        QVERIFY(client.isConnectedTo("127.0.0.1", m_server->serverPort()));

        client.registerAccount("alice", "motdepasse");
        QVERIFY(succeeded.wait(TimeoutMs));
        QCOMPARE(succeeded.takeFirst().at(0).toString(), Type::Register);

        client.login("alice", "motdepasse");
        QVERIFY(succeeded.wait(TimeoutMs));
        QCOMPARE(succeeded.takeFirst().at(0).toString(), Type::Login);
        QVERIFY(m_server->isOnline("alice"));
    }

    void serverErrorBecomesSignal()
    {
        NetworkClient client;
        QSignalSpy connected(&client, &NetworkClient::connected);
        QSignalSpy failed(&client, &NetworkClient::requestFailed);
        client.connectToServer("127.0.0.1", m_server->serverPort());
        QVERIFY(connected.wait(TimeoutMs));

        client.login("inconnu", "motdepasse");
        QVERIFY(failed.wait(TimeoutMs));
        const QList<QVariant> args = failed.takeFirst();
        QCOMPARE(args.at(0).toString(), Type::Login);
        QCOMPARE(args.at(1).toString(), ErrorCode::BadCredentials);
        QCOMPARE(args.at(2).toString(), errorMessage(ErrorCode::BadCredentials));
    }

    // Serveur absent : un message d'erreur, et pas de signal disconnected().
    void serverDownGivesConnectionFailed()
    {
        const quint16 freePort = m_server->serverPort();
        m_server.reset(); // plus personne n'écoute sur ce port

        NetworkClient client;
        QSignalSpy failed(&client, &NetworkClient::connectionFailed);
        QSignalSpy disconnected(&client, &NetworkClient::disconnected);
        client.connectToServer("127.0.0.1", freePort);
        QVERIFY(failed.wait(TimeoutMs));
        QVERIFY(!failed.first().at(0).toString().isEmpty());
        QCOMPARE(disconnected.count(), 0);
    }

    // Arrêt du serveur pendant la session : le client est prévenu.
    void serverStopGivesDisconnected()
    {
        NetworkClient client;
        QSignalSpy connected(&client, &NetworkClient::connected);
        QSignalSpy disconnected(&client, &NetworkClient::disconnected);
        client.connectToServer("127.0.0.1", m_server->serverPort());
        QVERIFY(connected.wait(TimeoutMs));

        m_server.reset();
        QVERIFY(disconnected.wait(TimeoutMs));
        QVERIFY(!client.isConnected());
    }

    // Déconnexion propre : le serveur libère le compte.
    void disconnectFromServerSendsQuit()
    {
        NetworkClient client;
        QSignalSpy connected(&client, &NetworkClient::connected);
        QSignalSpy succeeded(&client, &NetworkClient::requestSucceeded);
        QSignalSpy disconnected(&client, &NetworkClient::disconnected);
        client.connectToServer("127.0.0.1", m_server->serverPort());
        QVERIFY(connected.wait(TimeoutMs));
        client.registerAccount("alice", "motdepasse");
        QVERIFY(succeeded.wait(TimeoutMs));
        client.login("alice", "motdepasse");
        QVERIFY(succeeded.wait(TimeoutMs));
        QCOMPARE(m_server->onlineCount(), 1);

        client.disconnectFromServer();
        QTRY_COMPARE_WITH_TIMEOUT(m_server->onlineCount(), 0, TimeoutMs);
        QTRY_COMPARE_WITH_TIMEOUT(disconnected.count(), 1, TimeoutMs);
    }
};

QTEST_GUILESS_MAIN(TestNetworkClient)
#include "tst_networkclient.moc"

#include <QtTest>

#include <QLoggingCategory>
#include <QTcpServer>
#include <QTcpSocket>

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

    // Phase 7 : un serveur défaillant (faux serveur) envoie n'importe quoi.
    // Les messages illisibles ou incomplets sont ignorés ; une ligne trop
    // longue coupe la connexion. Le client ne plante jamais.
    void garbageFromServerIgnored()
    {
        QTcpServer fake;
        QVERIFY(fake.listen(QHostAddress::LocalHost));
        NetworkClient client;
        QSignalSpy connected(&client, &NetworkClient::connected);
        QSignalSpy status(&client, &NetworkClient::statusChanged);
        QSignalSpy privateMsg(&client, &NetworkClient::privateMessageReceived);
        QSignalSpy roomMsg(&client, &NetworkClient::roomMessageReceived);
        QSignalSpy joined(&client, &NetworkClient::roomJoined);
        QSignalSpy disconnected(&client, &NetworkClient::disconnected);
        client.connectToServer("127.0.0.1", fake.serverPort());
        QVERIFY(connected.wait(TimeoutMs));
        // La connexion a pu être acceptée pendant connected.wait() : on attend
        // qu'elle soit en file, sans exiger une nouvelle arrivée.
        QTRY_VERIFY_WITH_TIMEOUT(fake.hasPendingConnections(), TimeoutMs);
        QTcpSocket *peer = fake.nextPendingConnection();

        peer->write("pas du json\n[1,2]\n{}\n{\"type\":42}\n");
        peer->write(R"({"type":"private_msg","from":"bob"})" "\n");     // champs manquants
        peer->write(R"({"type":"room_msg","room":7,"from":"bob","text":"x"})" "\n");
        peer->write(R"({"type":"join","room":"reseau"})" "\n");            // pseudo manquant
        peer->write(R"({"type":"status","pseudo":"bob","online":true})" "\n"); // valide
        QVERIFY(status.wait(TimeoutMs));
        QCOMPARE(status.count(), 1);
        QCOMPARE(privateMsg.count(), 0);
        QCOMPARE(roomMsg.count(), 0);
        QCOMPARE(joined.count(), 0);

        // Heure illisible : le message est gardé, avec l'heure de réception.
        peer->write(R"({"type":"private_msg","from":"bob","to":"alice","text":"hey","time":"hier"})" "\n");
        QVERIFY(privateMsg.wait(TimeoutMs));
        QVERIFY(privateMsg.first().at(3).toDateTime().isValid());

        peer->write(QByteArray(MaxLineSize + 10, 'a'));
        QVERIFY(disconnected.wait(TimeoutMs));
        QVERIFY(!client.isConnected());
    }
};

QTEST_GUILESS_MAIN(TestNetworkClient)
#include "tst_networkclient.moc"

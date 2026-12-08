#include <QtTest>

#include <QLoggingCategory>
#include <QTcpSocket>

#include <memory>

#include "ChatServer.h"
#include "Database.h"
#include "LineBuffer.h"
#include "Protocol.h"

using namespace Protocol;

namespace {

constexpr int TimeoutMs = 5000;

// Client de test minimal. Le serveur tourne dans le même thread : on ne peut
// pas utiliser waitForReadyRead() (il bloquerait le serveur). QTest::qWaitFor
// fait tourner la boucle d'événements pendant l'attente.
class TestClient
{
public:
    explicit TestClient(quint16 port)
    {
        m_socket.connectToHost(QHostAddress::LocalHost, port);
    }

    bool waitConnected()
    {
        return QTest::qWaitFor([&] { return m_socket.state() == QAbstractSocket::ConnectedState; },
                               TimeoutMs);
    }

    bool waitDisconnected()
    {
        return QTest::qWaitFor([&] { return m_socket.state() == QAbstractSocket::UnconnectedState; },
                               TimeoutMs);
    }

    void send(const QJsonObject &message) { m_socket.write(encode(message)); }
    void sendRaw(const QByteArray &bytes) { m_socket.write(bytes); }
    void abort() { m_socket.abort(); }

    // Prochain message reçu, ou objet vide après 5 s sans réponse.
    QJsonObject receive()
    {
        const bool received = QTest::qWaitFor([&] {
            m_buffer.append(m_socket.readAll());
            for (const QByteArray &line : m_buffer.takeLines())
                m_pending.append(decode(line).value_or(QJsonObject()));
            return !m_pending.isEmpty();
        }, TimeoutMs);
        return received ? m_pending.takeFirst() : QJsonObject();
    }

private:
    QTcpSocket m_socket;
    LineBuffer m_buffer;
    QList<QJsonObject> m_pending;
};

} // namespace

class TestServer : public QObject
{
    Q_OBJECT

private:
    std::unique_ptr<Database> m_db;
    std::unique_ptr<ChatServer> m_server;

    quint16 port() const { return m_server->serverPort(); }

    std::unique_ptr<TestClient> connectClient()
    {
        auto client = std::make_unique<TestClient>(port());
        if (!client->waitConnected())
            return nullptr;
        return client;
    }

    // Inscrit puis connecte un compte ; renvoie la réponse au login.
    QJsonObject registerAndLogin(TestClient &client, const QString &pseudo)
    {
        client.send(registerRequest(pseudo, "motdepasse"));
        client.receive();
        client.send(loginRequest(pseudo, "motdepasse"));
        return client.receive();
    }

private slots:
    void initTestCase()
    {
        // Le journal du serveur (qInfo) encombrerait la sortie des tests.
        QLoggingCategory::setFilterRules("default.info=false");
    }

    // Base en mémoire et serveur neufs pour chaque test ; port 0 = port libre.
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

    // T01 et critère de recette : compte créé puis connexion.
    void registerThenLogin()
    {
        auto client = connectClient();
        QVERIFY(client);
        client->send(registerRequest("alice", "motdepasse"));
        QCOMPARE(client->receive(), okReply(Type::Register));
        client->send(loginRequest("alice", "motdepasse"));
        QCOMPARE(client->receive(), okReply(Type::Login));
        QVERIFY(m_server->isOnline("alice"));
    }

    void loginIgnoresCase()
    {
        auto client = connectClient();
        QVERIFY(client);
        client->send(registerRequest("Alice", "motdepasse"));
        client->receive();
        client->send(loginRequest("ALICE", "motdepasse"));
        QCOMPARE(client->receive(), okReply(Type::Login));
    }

    // T01 : créer deux fois le même pseudo.
    void duplicatePseudoRefused()
    {
        auto client = connectClient();
        QVERIFY(client);
        client->send(registerRequest("alice", "motdepasse"));
        client->receive();
        client->send(registerRequest("ALICE", "autremotdepasse"));
        QCOMPARE(client->receive(), errorReply(Type::Register, ErrorCode::PseudoTaken));
    }

    void invalidRegistrationsRefused()
    {
        auto client = connectClient();
        QVERIFY(client);
        client->send(registerRequest("al", "motdepasse"));
        QCOMPARE(client->receive(), errorReply(Type::Register, ErrorCode::InvalidPseudo));
        client->send(registerRequest("alice", "court"));
        QCOMPARE(client->receive(), errorReply(Type::Register, ErrorCode::WeakPassword));
    }

    // T02 : mauvais mot de passe ; même réponse pour un compte inconnu.
    void badCredentialsRefused()
    {
        auto client = connectClient();
        QVERIFY(client);
        client->send(registerRequest("alice", "motdepasse"));
        client->receive();
        client->send(loginRequest("alice", "mauvais-mdp"));
        QCOMPARE(client->receive(), errorReply(Type::Login, ErrorCode::BadCredentials));
        client->send(loginRequest("inconnu", "motdepasse"));
        QCOMPARE(client->receive(), errorReply(Type::Login, ErrorCode::BadCredentials));
        QVERIFY(!m_server->isOnline("alice"));
    }

    void requestsBeforeLoginRefused()
    {
        auto client = connectClient();
        QVERIFY(client);
        client->send(searchRequest("bo"));
        QCOMPARE(client->receive(), errorReply(Type::Search, ErrorCode::NotAuthenticated));
    }

    // Après register, l'utilisateur n'est pas connecté : il doit envoyer login.
    void registerDoesNotLogIn()
    {
        auto client = connectClient();
        QVERIFY(client);
        client->send(registerRequest("alice", "motdepasse"));
        client->receive();
        QVERIFY(!m_server->isOnline("alice"));
        client->send(contactsRequest());
        QCOMPARE(client->receive(), errorReply(Type::Contacts, ErrorCode::NotAuthenticated));
    }

    // Une seule session active par compte.
    void secondSessionRefused()
    {
        auto first = connectClient();
        auto second = connectClient();
        QVERIFY(first && second);
        QCOMPARE(registerAndLogin(*first, "alice"), okReply(Type::Login));
        second->send(loginRequest("alice", "motdepasse"));
        QCOMPARE(second->receive(), errorReply(Type::Login, ErrorCode::AlreadyConnected));
    }

    // T08 : fermeture brutale d'un client. Le serveur survit et libère le compte.
    void abruptDisconnectFreesAccount()
    {
        auto first = connectClient();
        QVERIFY(first);
        QCOMPARE(registerAndLogin(*first, "alice"), okReply(Type::Login));
        first->abort();
        QTRY_COMPARE_WITH_TIMEOUT(m_server->onlineCount(), 0, TimeoutMs);
        QTRY_COMPARE_WITH_TIMEOUT(m_server->sessionCount(), 0, TimeoutMs);

        auto second = connectClient();
        QVERIFY(second);
        second->send(loginRequest("alice", "motdepasse"));
        QCOMPARE(second->receive(), okReply(Type::Login));
    }

    void quitClosesConnection()
    {
        auto client = connectClient();
        QVERIFY(client);
        QCOMPARE(registerAndLogin(*client, "alice"), okReply(Type::Login));
        client->send(quitRequest());
        QVERIFY(client->waitDisconnected());
        QTRY_COMPARE_WITH_TIMEOUT(m_server->onlineCount(), 0, TimeoutMs);
    }

    // Critère de recette : JSON invalide ou champ manquant, sans plantage.
    void badFormatKeepsConnectionOpen()
    {
        auto client = connectClient();
        QVERIFY(client);
        client->sendRaw("ceci n'est pas du JSON\n");
        QCOMPARE(client->receive(), errorReply(QString(), ErrorCode::BadFormat));
        client->sendRaw(R"({"type":"login","pseudo":"alice"})" "\n"); // mot de passe absent
        QCOMPARE(client->receive(), errorReply(Type::Login, ErrorCode::BadFormat));
        client->sendRaw(R"({"type":"register","pseudo":42,"password":"motdepasse"})" "\n");
        QCOMPARE(client->receive(), errorReply(Type::Register, ErrorCode::BadFormat));
        // La connexion est toujours utilisable.
        client->send(registerRequest("alice", "motdepasse"));
        QCOMPARE(client->receive(), okReply(Type::Register));
    }

    // Critère de recette : ligne trop longue -> connexion fermée, serveur intact.
    void tooLongLineClosesConnection()
    {
        auto attacker = connectClient();
        QVERIFY(attacker);
        attacker->sendRaw(QByteArray(MaxLineSize + 100, 'x'));
        QVERIFY(attacker->waitDisconnected());

        auto client = connectClient();
        QVERIFY(client);
        client->send(registerRequest("alice", "motdepasse"));
        QCOMPARE(client->receive(), okReply(Type::Register));
    }

    // Les lignes coupées et collées sont bien gérées à travers le vrai réseau.
    void splitAndGluedRequests()
    {
        auto client = connectClient();
        QVERIFY(client);
        const QByteArray reg = encode(registerRequest("alice", "motdepasse"));
        client->sendRaw(reg.left(10));
        QTest::qWait(50);
        client->sendRaw(reg.mid(10) + encode(loginRequest("alice", "motdepasse")));
        QCOMPARE(client->receive(), okReply(Type::Register));
        QCOMPARE(client->receive(), okReply(Type::Login));
    }

    // --- Phase 4 : recherche, contacts, statuts ---

    // Connexion : ok, puis la liste des contacts (figure 4).
    void loginSendsContactList()
    {
        auto client = connectClient();
        QVERIFY(client);
        QCOMPARE(registerAndLogin(*client, "alice"), okReply(Type::Login));
        QCOMPARE(client->receive(), contactList({}));
    }

    void searchExcludesSelf()
    {
        auto client = connectClient();
        QVERIFY(client);
        for (const char *p : {"bob", "boris", "albert"}) {
            client->send(registerRequest(p, "motdepasse"));
            client->receive();
        }
        QCOMPARE(registerAndLogin(*client, "bobby"), okReply(Type::Login));
        client->receive(); // liste des contacts
        client->send(searchRequest("bo"));
        QCOMPARE(client->receive(), searchResult({"bob", "boris"}));
        client->send(searchRequest(""));
        QCOMPARE(client->receive(), searchResult({}));
    }

    void addContactErrors()
    {
        auto client = connectClient();
        QVERIFY(client);
        client->send(registerRequest("bob", "motdepasse"));
        client->receive();
        QCOMPARE(registerAndLogin(*client, "alice"), okReply(Type::Login));
        client->receive();

        client->send(addContactRequest("inconnu"));
        QCOMPARE(client->receive(), errorReply(Type::AddContact, ErrorCode::UserNotFound));
        client->send(addContactRequest("ALICE"));
        QCOMPARE(client->receive(), errorReply(Type::AddContact, ErrorCode::SelfContact));
        client->send(addContactRequest("bob"));
        QCOMPARE(client->receive(), okReply(Type::AddContact));
        QCOMPARE(client->receive(), contactList({{"bob", false}}));
        client->send(addContactRequest("Bob"));
        QCOMPARE(client->receive(), errorReply(Type::AddContact, ErrorCode::ContactExists));
        client->send(contactsRequest());
        QCOMPARE(client->receive(), contactList({{"bob", false}}));
    }

    // Critère de fin de phase 4 : statut mis à jour entre deux clients.
    // Alice a Bob en contact ; Bob se connecte puis coupe brutalement.
    void statusUpdatedBetweenTwoClients()
    {
        auto alice = connectClient();
        auto bob = connectClient();
        QVERIFY(alice && bob);
        bob->send(registerRequest("bob", "motdepasse"));
        QCOMPARE(bob->receive(), okReply(Type::Register));
        QCOMPARE(registerAndLogin(*alice, "alice"), okReply(Type::Login));
        alice->receive();
        alice->send(addContactRequest("bob"));
        alice->receive();
        QCOMPARE(alice->receive(), contactList({{"bob", false}}));

        bob->send(loginRequest("bob", "motdepasse"));
        QCOMPARE(bob->receive(), okReply(Type::Login));
        QCOMPARE(alice->receive(), statusEvent("bob", true));

        bob->abort(); // fermeture brutale
        QCOMPARE(alice->receive(), statusEvent("bob", false));
    }

    // Relation à sens unique : Bob n'a pas Alice en contact, il n'est pas prévenu.
    void statusOnlySentToWatchers()
    {
        auto alice = connectClient();
        auto bob = connectClient();
        QVERIFY(alice && bob);
        QCOMPARE(registerAndLogin(*bob, "bob"), okReply(Type::Login));
        bob->receive();
        QCOMPARE(registerAndLogin(*alice, "alice"), okReply(Type::Login));
        alice->receive();
        alice->send(addContactRequest("bob"));
        alice->receive();
        QCOMPARE(alice->receive(), contactList({{"bob", true}})); // statut à jour à l'ajout

        alice->send(quitRequest());
        QVERIFY(alice->waitDisconnected());
        bob->send(contactsRequest());
        // Le prochain message de Bob est sa réponse, pas un statut d'Alice.
        QCOMPARE(bob->receive(), contactList({}));
    }

    // Critère de recette : au moins 10 clients connectés simultanément.
    void tenClientsAtOnce()
    {
        std::vector<std::unique_ptr<TestClient>> clients;
        for (int i = 0; i < 10; ++i) {
            clients.push_back(connectClient());
            QVERIFY(clients.back());
        }
        for (int i = 0; i < 10; ++i)
            QCOMPARE(registerAndLogin(*clients[i], QStringLiteral("user%1").arg(i)), okReply(Type::Login));
        QCOMPARE(m_server->onlineCount(), 10);
    }
};

QTEST_GUILESS_MAIN(TestServer)
#include "tst_server.moc"

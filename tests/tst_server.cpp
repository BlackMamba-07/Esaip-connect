#include <QtTest>

#include <QElapsedTimer>
#include <QLoggingCategory>
#include <QSet>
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

    // Client connecté et authentifié, liste des contacts déjà lue.
    std::unique_ptr<TestClient> loggedInClient(const QString &pseudo)
    {
        auto client = connectClient();
        if (!client || registerAndLogin(*client, pseudo) != loginOkReply(pseudo))
            return nullptr;
        client->receive(); // liste des contacts
        return client;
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
        QCOMPARE(client->receive(), loginOkReply("alice"));
        QVERIFY(m_server->isOnline("alice"));
    }

    void loginIgnoresCase()
    {
        auto client = connectClient();
        QVERIFY(client);
        client->send(registerRequest("Alice", "motdepasse"));
        client->receive();
        client->send(loginRequest("ALICE", "motdepasse"));
        QCOMPARE(client->receive(), loginOkReply("Alice")); // casse d'origine renvoyée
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
        QCOMPARE(registerAndLogin(*first, "alice"), loginOkReply("alice"));
        second->send(loginRequest("alice", "motdepasse"));
        QCOMPARE(second->receive(), errorReply(Type::Login, ErrorCode::AlreadyConnected));
    }

    // T08 : fermeture brutale d'un client. Le serveur survit et libère le compte.
    void abruptDisconnectFreesAccount()
    {
        auto first = connectClient();
        QVERIFY(first);
        QCOMPARE(registerAndLogin(*first, "alice"), loginOkReply("alice"));
        first->abort();
        QTRY_COMPARE_WITH_TIMEOUT(m_server->onlineCount(), 0, TimeoutMs);
        QTRY_COMPARE_WITH_TIMEOUT(m_server->sessionCount(), 0, TimeoutMs);

        auto second = connectClient();
        QVERIFY(second);
        second->send(loginRequest("alice", "motdepasse"));
        QCOMPARE(second->receive(), loginOkReply("alice"));
    }

    void quitClosesConnection()
    {
        auto client = connectClient();
        QVERIFY(client);
        QCOMPARE(registerAndLogin(*client, "alice"), loginOkReply("alice"));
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
        QCOMPARE(client->receive(), loginOkReply("alice"));
    }

    // --- Phase 4 : recherche, contacts, statuts ---

    // Connexion : ok, puis la liste des contacts (figure 4).
    void loginSendsContactList()
    {
        auto client = connectClient();
        QVERIFY(client);
        QCOMPARE(registerAndLogin(*client, "alice"), loginOkReply("alice"));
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
        QCOMPARE(registerAndLogin(*client, "bobby"), loginOkReply("bobby"));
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
        QCOMPARE(registerAndLogin(*client, "alice"), loginOkReply("alice"));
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
        QCOMPARE(registerAndLogin(*alice, "alice"), loginOkReply("alice"));
        alice->receive();
        alice->send(addContactRequest("bob"));
        alice->receive();
        QCOMPARE(alice->receive(), contactList({{"bob", false}}));

        bob->send(loginRequest("bob", "motdepasse"));
        QCOMPARE(bob->receive(), loginOkReply("bob"));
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
        QCOMPARE(registerAndLogin(*bob, "bob"), loginOkReply("bob"));
        bob->receive();
        QCOMPARE(registerAndLogin(*alice, "alice"), loginOkReply("alice"));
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

    // --- Phase 5 : messages privés ---

    // T05 et critère de fin de phase 5 : Alice écrit à Bob, Carol connectée ;
    // seul Bob reçoit (Alice reçoit l'écho de son propre message).
    void privateMessageOnlyToRecipient()
    {
        auto alice = connectClient();
        auto bob = connectClient();
        auto carol = connectClient();
        QVERIFY(alice && bob && carol);
        for (auto *c : {alice.get(), bob.get(), carol.get()}) {
            const QString name = c == alice.get() ? "alice" : c == bob.get() ? "bob" : "carol";
            QCOMPARE(registerAndLogin(*c, name), loginOkReply(name));
            c->receive(); // liste des contacts
        }

        QElapsedTimer timer;
        timer.start();
        // Un "from" falsifié est ignoré : c'est le serveur qui fixe l'expéditeur.
        QJsonObject request = privateMessageRequest("bob", "Salut !");
        request.insert("from", "mallory");
        alice->send(request);

        const QJsonObject received = bob->receive();
        const qint64 elapsed = timer.elapsed();
        QCOMPARE(received.value("type").toString(), Type::PrivateMsg);
        QCOMPARE(received.value("from").toString(), QStringLiteral("alice"));
        QCOMPARE(received.value("to").toString(), QStringLiteral("bob"));
        QCOMPARE(received.value("text").toString(), QStringLiteral("Salut !"));
        QVERIFY2(elapsed < 1000, qPrintable(QStringLiteral("%1 ms").arg(elapsed)));

        // Heure fixée par le serveur, en UTC, il y a moins de 5 secondes.
        const QDateTime time = parseTime(received.value("time").toString());
        QVERIFY(time.isValid());
        QVERIFY(received.value("time").toString().endsWith('Z'));
        QVERIFY(qAbs(time.secsTo(QDateTime::currentDateTimeUtc())) < 5);

        QCOMPARE(alice->receive(), received); // écho identique pour l'expéditeur

        // Carol ne reçoit rien : son prochain message est la réponse à sa requête.
        carol->send(contactsRequest());
        QCOMPARE(carol->receive(), contactList({}));
    }

    void privateMessageRecipientCaseIgnored()
    {
        auto alice = connectClient();
        auto bob = connectClient();
        QVERIFY(alice && bob);
        QCOMPARE(registerAndLogin(*alice, "alice"), loginOkReply("alice"));
        alice->receive();
        QCOMPARE(registerAndLogin(*bob, "Bob"), loginOkReply("Bob"));
        bob->receive();
        alice->send(privateMessageRequest("BOB", "hey"));
        QCOMPARE(bob->receive().value("to").toString(), QStringLiteral("Bob")); // casse d'origine
    }

    // T06 et autres refus.
    void privateMessageErrors()
    {
        auto alice = connectClient();
        auto bob = connectClient();
        QVERIFY(alice && bob);
        bob->send(registerRequest("bob", "motdepasse")); // compte existant, hors ligne
        bob->receive();
        alice->send(privateMessageRequest("bob", "avant login"));
        QCOMPARE(alice->receive(), errorReply(Type::PrivateMsg, ErrorCode::NotAuthenticated));

        QCOMPARE(registerAndLogin(*alice, "alice"), loginOkReply("alice"));
        alice->receive();

        alice->send(privateMessageRequest("bob", "Tu es là ?"));
        QCOMPARE(alice->receive(), errorReply(Type::PrivateMsg, ErrorCode::UserOffline));
        alice->send(privateMessageRequest("personne", "Allô"));
        QCOMPARE(alice->receive(), errorReply(Type::PrivateMsg, ErrorCode::UserNotFound));
        alice->send(privateMessageRequest("bob", "   "));
        QCOMPARE(alice->receive(), errorReply(Type::PrivateMsg, ErrorCode::InvalidMessage));
        alice->send(privateMessageRequest("bob", QString(2001, 'a')));
        QCOMPARE(alice->receive(), errorReply(Type::PrivateMsg, ErrorCode::InvalidMessage));
        alice->sendRaw(R"({"type":"private_msg","to":"bob"})" "\n");
        QCOMPARE(alice->receive(), errorReply(Type::PrivateMsg, ErrorCode::BadFormat));
    }

    void longestMessageAccepted()
    {
        auto alice = connectClient();
        auto bob = connectClient();
        QVERIFY(alice && bob);
        QCOMPARE(registerAndLogin(*alice, "alice"), loginOkReply("alice"));
        alice->receive();
        QCOMPARE(registerAndLogin(*bob, "bob"), loginOkReply("bob"));
        bob->receive();
        // 2 000 caractères accentués : plus de 2 000 octets, toujours sous 16 Ko.
        const QString text(2000, QChar(u'é'));
        alice->send(privateMessageRequest("bob", text));
        QCOMPARE(bob->receive().value("text").toString(), text);
    }

    // Phase 6 : trois clients discutent dans un salon.
    void threeClientsChatInRoom()
    {
        auto alice = loggedInClient("alice");
        auto bob = loggedInClient("bob");
        auto carol = loggedInClient("carol");
        auto dave = loggedInClient("dave"); // connecté mais pas dans le salon
        QVERIFY(alice && bob && carol && dave);

        // Chaque entrée est annoncée à tous les membres, avec la liste à jour.
        alice->send(joinRequest("reseau"));
        QCOMPARE(alice->receive(), joinEvent("reseau", "alice", {"alice"}));
        bob->send(joinRequest("reseau"));
        const QJsonObject bobJoined = joinEvent("reseau", "bob", {"alice", "bob"});
        QCOMPARE(bob->receive(), bobJoined);
        QCOMPARE(alice->receive(), bobJoined);
        carol->send(joinRequest("Reseau")); // même salon : nom mis en minuscules
        const QJsonObject carolJoined = joinEvent("reseau", "carol", {"alice", "bob", "carol"});
        for (auto *c : {alice.get(), bob.get(), carol.get()})
            QCOMPARE(c->receive(), carolJoined);
        QCOMPARE(m_server->rooms().roomCount(), 1);

        // Un message de salon arrive à tous les membres, l'expéditeur compris.
        QJsonObject request = roomMessageRequest("reseau", "Bonjour à tous");
        request.insert("from", "mallory"); // ignoré
        bob->send(request);
        const QJsonObject message = alice->receive();
        QCOMPARE(message.value("type").toString(), Type::RoomMsg);
        QCOMPARE(message.value("room").toString(), QStringLiteral("reseau"));
        QCOMPARE(message.value("from").toString(), QStringLiteral("bob"));
        QCOMPARE(message.value("text").toString(), QStringLiteral("Bonjour à tous"));
        QVERIFY(message.value("time").toString().endsWith('Z'));
        QCOMPARE(bob->receive(), message);
        QCOMPARE(carol->receive(), message);

        // Dave, hors du salon, n'a rien reçu.
        dave->send(contactsRequest());
        QCOMPARE(dave->receive(), contactList({}));
    }

    void leaveNotifiesMembersAndDeletesEmptyRoom()
    {
        auto alice = loggedInClient("alice");
        auto bob = loggedInClient("bob");
        QVERIFY(alice && bob);
        alice->send(joinRequest("reseau"));
        alice->receive();
        bob->send(joinRequest("reseau"));
        bob->receive();
        alice->receive();

        // Celui qui part reçoit la confirmation, les autres sont prévenus.
        bob->send(leaveRequest("reseau"));
        QCOMPARE(bob->receive(), leaveEvent("reseau", "bob"));
        QCOMPARE(alice->receive(), leaveEvent("reseau", "bob"));
        QCOMPARE(m_server->rooms().members("reseau"), QStringList{"alice"});

        // Plus membre : ni message ni nouveau départ possible.
        bob->send(roomMessageRequest("reseau", "encore là ?"));
        QCOMPARE(bob->receive(), errorReply(Type::RoomMsg, ErrorCode::NotInRoom));
        bob->send(leaveRequest("reseau"));
        QCOMPARE(bob->receive(), errorReply(Type::Leave, ErrorCode::NotInRoom));

        alice->send(leaveRequest("reseau"));
        QCOMPARE(alice->receive(), leaveEvent("reseau", "alice"));
        QCOMPARE(m_server->rooms().roomCount(), 0); // salon vide supprimé
    }

    // Déconnexion brutale : les autres membres voient le départ.
    void disconnectLeavesRooms()
    {
        auto alice = loggedInClient("alice");
        auto bob = loggedInClient("bob");
        QVERIFY(alice && bob);
        for (const QString &room : QStringList{"reseau", "projet"}) {
            alice->send(joinRequest(room));
            alice->receive();
        }
        bob->send(joinRequest("reseau"));
        bob->receive();
        alice->receive();

        alice->abort();
        QCOMPARE(bob->receive(), leaveEvent("reseau", "alice"));
        QVERIFY(QTest::qWaitFor([&] { return m_server->rooms().roomCount() == 1; }, TimeoutMs));
        QVERIFY(!m_server->rooms().exists("projet")); // n'avait plus de membre
        QCOMPARE(m_server->rooms().members("reseau"), QStringList{"bob"});
    }

    void joinTwiceOnlyRepliesToRequester()
    {
        auto alice = loggedInClient("alice");
        auto bob = loggedInClient("bob");
        QVERIFY(alice && bob);
        alice->send(joinRequest("reseau"));
        alice->receive();
        bob->send(joinRequest("reseau"));
        bob->receive();
        alice->receive();

        bob->send(joinRequest("reseau"));
        QCOMPARE(bob->receive(), joinEvent("reseau", "bob", {"alice", "bob"}));
        // Alice n'est pas prévenue une deuxième fois.
        alice->send(contactsRequest());
        QCOMPARE(alice->receive(), contactList({}));
    }

    void roomErrors()
    {
        auto alice = connectClient();
        QVERIFY(alice);
        alice->send(joinRequest("reseau"));
        QCOMPARE(alice->receive(), errorReply(Type::Join, ErrorCode::NotAuthenticated));
        QCOMPARE(registerAndLogin(*alice, "alice"), loginOkReply("alice"));
        alice->receive();

        for (const QString &bad : QStringList{"a", QString(31, 'x'), "mon salon", "salon!", "réseau"}) {
            alice->send(joinRequest(bad));
            QCOMPARE(alice->receive(), errorReply(Type::Join, ErrorCode::InvalidRoom));
        }
        alice->sendRaw(R"({"type":"join"})" "\n");
        QCOMPARE(alice->receive(), errorReply(Type::Join, ErrorCode::BadFormat));

        alice->send(roomMessageRequest("reseau", "personne ?"));
        QCOMPARE(alice->receive(), errorReply(Type::RoomMsg, ErrorCode::NotInRoom));
        alice->send(joinRequest("reseau"));
        alice->receive();
        alice->send(roomMessageRequest("reseau", "  "));
        QCOMPARE(alice->receive(), errorReply(Type::RoomMsg, ErrorCode::InvalidMessage));
        alice->send(roomMessageRequest("reseau", QString(2001, 'a')));
        QCOMPARE(alice->receive(), errorReply(Type::RoomMsg, ErrorCode::InvalidMessage));
        alice->sendRaw(R"({"type":"room_msg","room":"reseau"})" "\n");
        QCOMPARE(alice->receive(), errorReply(Type::RoomMsg, ErrorCode::BadFormat));
    }

    // Phase 7 : entrées malformées de toutes sortes, avant et après connexion.
    // Le serveur répond par une erreur, ne plante pas et la session reste utilisable.
    void malformedInputsNeverCrash()
    {
        const QList<QByteArray> garbage = {
            "pas du json", "{", "}", "[]", "[1,2]", "42", "\"texte\"", "null", "true",
            "{}", R"({"type":42})", R"({"type":null})", R"({"type":""})", R"({"type":"inconnu"})",
            R"({"type":["login"]})", R"({"type":{"a":1}})",
            R"({"type":"register","pseudo":null,"password":"motdepasse"})",
            R"({"type":"login","pseudo":"alice","password":12345678})",
            R"({"type":"search"})", R"({"type":"search","query":["bo"]})",
            R"({"type":"add_contact","pseudo":{}})",
            R"({"type":"private_msg","to":42,"text":"x"})",
            R"({"type":"private_msg","to":"bob","text":null})",
            R"({"type":"join","room":42})", R"({"type":"join","room":""})",
            R"({"type":"leave"})", R"({"type":"room_msg","room":"reseau","text":7})",
            " ", "\x01\x02\x03", "\xff\xfe\xfd" /* UTF-8 invalide */, "{\"type\":\"login\"",
        };
        auto victim = connectClient();
        auto bob = loggedInClient("bob");
        QVERIFY(victim && bob);

        for (int pass = 0; pass < 2; ++pass) { // pass 0 : anonyme ; pass 1 : connecté
            for (const QByteArray &line : garbage) {
                victim->sendRaw(line + '\n');
                const QJsonObject reply = victim->receive();
                QVERIFY2(reply.value("type").toString() == Type::Error, line.constData());
            }
            if (pass == 0) {
                QCOMPARE(registerAndLogin(*victim, "alice"), loginOkReply("alice"));
                victim->receive();
            }
        }
        // La session fonctionne toujours, et l'autre client aussi.
        victim->send(privateMessageRequest("bob", "toujours là"));
        QCOMPARE(bob->receive().value("text").toString(), QStringLiteral("toujours là"));
        QCOMPARE(m_server->onlineCount(), 2);
    }

    // Recette : 10 clients dans un même salon, chacun écrit, tous reçoivent tout.
    void tenClientsInOneRoom()
    {
        std::vector<std::unique_ptr<TestClient>> clients;
        for (int i = 0; i < 10; ++i) {
            clients.push_back(loggedInClient(QStringLiteral("user%1").arg(i)));
            QVERIFY(clients.back());
            clients.back()->send(joinRequest("amphi"));
            // Le nouveau et chaque membre déjà présent reçoivent l'annonce.
            for (int j = 0; j <= i; ++j)
                QCOMPARE(clients[j]->receive().value("pseudo").toString(), QStringLiteral("user%1").arg(i));
        }
        for (int i = 0; i < 10; ++i)
            clients[i]->send(roomMessageRequest("amphi", QStringLiteral("message %1").arg(i)));
        for (auto &client : clients) {
            QSet<QString> texts;
            for (int i = 0; i < 10; ++i)
                texts.insert(client->receive().value("text").toString());
            QCOMPARE(texts.size(), 10);
        }
    }

    // --- F8 : historique des messages privés ---

    // Les messages délivrés sont enregistrés et relus après reconnexion,
    // dans l'ordre, et seulement par les deux personnes concernées.
    void historyAfterReconnect()
    {
        auto alice = loggedInClient("alice");
        auto bob = loggedInClient("Bob");
        auto carol = loggedInClient("carol");
        QVERIFY(alice && bob && carol);
        alice->send(privateMessageRequest("bob", "Salut"));
        bob->receive();
        alice->receive();
        bob->send(privateMessageRequest("alice", "Coucou"));
        alice->receive();
        bob->receive();
        carol->send(privateMessageRequest("alice", "Message de carol"));
        alice->receive();
        carol->receive();

        // Alice se déconnecte puis revient.
        alice->send(quitRequest());
        QVERIFY(alice->waitDisconnected());
        alice = connectClient();
        QVERIFY(alice);
        alice->send(loginRequest("alice", "motdepasse"));
        QCOMPARE(alice->receive().value("type").toString(), Type::Ok);
        alice->receive(); // contacts

        alice->send(historyRequest("BOB"));
        const QJsonObject reply = alice->receive();
        QCOMPARE(reply.value("type").toString(), Type::History);
        QCOMPARE(reply.value("with").toString(), QStringLiteral("Bob")); // casse d'origine
        const QList<HistoryMessage> messages = parseHistory(reply);
        QCOMPARE(messages.size(), 2); // pas le message de carol
        QCOMPARE(messages[0].from, QStringLiteral("alice"));
        QCOMPARE(messages[0].text, QStringLiteral("Salut"));
        QCOMPARE(messages[1].from, QStringLiteral("Bob"));
        QCOMPARE(messages[1].text, QStringLiteral("Coucou"));
        QVERIFY(messages[1].time.isValid());

        // Carol ne voit que sa propre conversation avec alice, jamais alice-bob.
        carol->send(historyRequest("bob"));
        QCOMPARE(parseHistory(carol->receive()).size(), 0);
        carol->send(historyRequest("alice"));
        QCOMPARE(parseHistory(carol->receive()).size(), 1);
    }

    // Un message refusé (destinataire hors ligne) n'est pas enregistré.
    void refusedMessageNotRecorded()
    {
        auto alice = loggedInClient("alice");
        QVERIFY(alice);
        auto bob = connectClient();
        QVERIFY(bob);
        bob->send(registerRequest("bob", "motdepasse"));
        bob->receive();
        alice->send(privateMessageRequest("bob", "Tu es là ?"));
        QCOMPARE(alice->receive(), errorReply(Type::PrivateMsg, ErrorCode::UserOffline));
        alice->send(historyRequest("bob"));
        QCOMPARE(alice->receive(), historyReply("bob", {}));
    }

    void historyErrors()
    {
        auto alice = connectClient();
        QVERIFY(alice);
        alice->send(historyRequest("bob"));
        QCOMPARE(alice->receive(), errorReply(Type::History, ErrorCode::NotAuthenticated));
        QCOMPARE(registerAndLogin(*alice, "alice"), loginOkReply("alice"));
        alice->receive();
        alice->send(historyRequest("personne"));
        QCOMPARE(alice->receive(), errorReply(Type::History, ErrorCode::UserNotFound));
        alice->send(historyRequest("x"));
        QCOMPARE(alice->receive(), errorReply(Type::History, ErrorCode::InvalidPseudo));
        alice->sendRaw("{\"type\":\"history\"}\n");
        QCOMPARE(alice->receive(), errorReply(Type::History, ErrorCode::BadFormat));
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
            QCOMPARE(registerAndLogin(*clients[i], QStringLiteral("user%1").arg(i)), loginOkReply(QStringLiteral("user%1").arg(i)));
        QCOMPARE(m_server->onlineCount(), 10);
    }
};

QTEST_GUILESS_MAIN(TestServer)
#include "tst_server.moc"

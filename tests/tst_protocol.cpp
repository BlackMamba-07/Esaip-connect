#include <QtTest>

#include "Protocol.h"

using namespace Protocol;

namespace {

// Objet JSON écrit tel qu'il apparaît dans le cahier des charges.
QJsonObject json(const char *text)
{
    return QJsonDocument::fromJson(text).object();
}

// Simule un aller-retour réseau : encodage, puis décodage de la ligne sans '\n'.
QJsonObject transmit(const QJsonObject &message)
{
    QByteArray line = encode(message);
    line.chop(1);
    return decode(line).value_or(QJsonObject());
}

} // namespace

class TestProtocol : public QObject
{
    Q_OBJECT

private slots:
    void constants()
    {
        QCOMPARE(DefaultPort, quint16(5050));
        QCOMPARE(MaxLineSize, 16384);
        QCOMPARE(MaxSearchResults, 20);
    }

    void encodeProducesOneCompactLine()
    {
        const QByteArray line = encode(quitRequest());
        QCOMPARE(line, QByteArray("{\"type\":\"quit\"}\n"));
    }

    void encodeEscapesNewlinesInText()
    {
        // Un texte sur plusieurs lignes ne doit jamais produire plusieurs lignes réseau.
        const QByteArray line = encode(privateMessageRequest("bob", "ligne 1\nligne 2"));
        QCOMPARE(line.count('\n'), 1);
        QVERIFY(line.endsWith('\n'));
        QCOMPARE(transmit(privateMessageRequest("bob", "ligne 1\nligne 2")).value("text").toString(),
                 QStringLiteral("ligne 1\nligne 2"));
    }

    void decodeAcceptsValidObject()
    {
        const auto message = decode(R"({"type":"login","pseudo":"alice","password":"motdepasse"})");
        QVERIFY(message.has_value());
        QCOMPARE(message->value("type").toString(), Type::Login);
        QCOMPARE(message->value("pseudo").toString(), QStringLiteral("alice"));
    }

    void decodeRejectsInvalid_data()
    {
        QTest::addColumn<QByteArray>("line");
        QTest::newRow("vide") << QByteArray("");
        QTest::newRow("pas du JSON") << QByteArray("bonjour");
        QTest::newRow("JSON tronqué") << QByteArray(R"({"type":"login")");
        QTest::newRow("tableau") << QByteArray("[1,2,3]");
        QTest::newRow("chaîne seule") << QByteArray(R"("login")");
        QTest::newRow("objet vide") << QByteArray("{}");
        QTest::newRow("type numérique") << QByteArray(R"({"type":42})");
        QTest::newRow("type nul") << QByteArray(R"({"type":null})");
    }

    void decodeRejectsInvalid()
    {
        QFETCH(QByteArray, line);
        QVERIFY(!decode(line).has_value());
    }

    void hasStringChecksType()
    {
        const QJsonObject message = json(R"({"type":"search","query":"bo","n":3})");
        QVERIFY(hasString(message, "query"));
        QVERIFY(!hasString(message, "n"));
        QVERIFY(!hasString(message, "absent"));
    }

    void roundTripKeepsUnicode()
    {
        const QString text = QStringLiteral("Café, élève, 日本語 et 😀");
        QCOMPARE(transmit(roomMessageRequest("reseau", text)).value("text").toString(), text);
    }

    void clientRequestsMatchSpec()
    {
        QCOMPARE(transmit(registerRequest("alice", "motdepasse")),
                 json(R"({"type":"register","pseudo":"alice","password":"motdepasse"})"));
        QCOMPARE(transmit(loginRequest("alice", "motdepasse")),
                 json(R"({"type":"login","pseudo":"alice","password":"motdepasse"})"));
        QCOMPARE(transmit(searchRequest("bo")), json(R"({"type":"search","query":"bo"})"));
        QCOMPARE(transmit(addContactRequest("bob")), json(R"({"type":"add_contact","pseudo":"bob"})"));
        QCOMPARE(transmit(contactsRequest()), json(R"({"type":"contacts"})"));
        QCOMPARE(transmit(privateMessageRequest("bob", "Salut !")),
                 json(R"({"type":"private_msg","to":"bob","text":"Salut !"})"));
        QCOMPARE(transmit(joinRequest("reseau")), json(R"({"type":"join","room":"reseau"})"));
        QCOMPARE(transmit(leaveRequest("reseau")), json(R"({"type":"leave","room":"reseau"})"));
        QCOMPARE(transmit(roomMessageRequest("reseau", "Bonjour")),
                 json(R"({"type":"room_msg","room":"reseau","text":"Bonjour"})"));
        QCOMPARE(transmit(quitRequest()), json(R"({"type":"quit"})"));
    }

    void serverMessagesMatchSpec()
    {
        const QDateTime t1(QDate(2026, 12, 2), QTime(14, 5), QTimeZone::UTC);
        const QDateTime t2(QDate(2026, 12, 2), QTime(14, 6), QTimeZone::UTC);

        QCOMPARE(transmit(okReply("register")), json(R"({"type":"ok","request":"register"})"));
        QCOMPARE(transmit(loginOkReply("Alice")),
                 json(R"({"type":"ok","request":"login","pseudo":"Alice"})"));
        QCOMPARE(transmit(errorReply("login", ErrorCode::BadCredentials)),
                 json(R"({"type":"error","request":"login","code":"BAD_CREDENTIALS","message":"Identifiants incorrects"})"));
        QCOMPARE(transmit(searchResult({"bob", "boris"})),
                 json(R"({"type":"search_result","users":["bob","boris"]})"));
        QCOMPARE(transmit(contactList({{"bob", true}})),
                 json(R"({"type":"contacts","list":[{"pseudo":"bob","online":true}]})"));
        QCOMPARE(transmit(statusEvent("bob", false)),
                 json(R"({"type":"status","pseudo":"bob","online":false})"));
        QCOMPARE(transmit(privateMessageEvent("alice", "bob", "Salut !", t1)),
                 json(R"({"type":"private_msg","from":"alice","to":"bob","text":"Salut !","time":"2026-12-02T14:05:00Z"})"));
        QCOMPARE(transmit(joinEvent("reseau", "alice", {"alice", "bob"})),
                 json(R"({"type":"join","room":"reseau","pseudo":"alice","members":["alice","bob"]})"));
        QCOMPARE(transmit(leaveEvent("reseau", "alice")),
                 json(R"({"type":"leave","room":"reseau","pseudo":"alice"})"));
        QCOMPARE(transmit(roomMessageEvent("reseau", "alice", "Bonjour", t2)),
                 json(R"({"type":"room_msg","room":"reseau","from":"alice","text":"Bonjour","time":"2026-12-02T14:06:00Z"})"));
    }

    void parseListsFromServer()
    {
        const QJsonObject contacts = transmit(contactList({{"bob", true}, {"carol", false}}));
        const QList<ContactInfo> parsed = parseContactList(contacts);
        QCOMPARE(parsed.size(), 2);
        QCOMPARE(parsed[0].pseudo, QStringLiteral("bob"));
        QVERIFY(parsed[0].online);
        QVERIFY(!parsed[1].online);

        QCOMPARE(toStringList(transmit(searchResult({"bob", "boris"})).value("users")),
                 (QStringList{"bob", "boris"}));
        // Éléments invalides ignorés plutôt que de planter.
        QCOMPARE(toStringList(json(R"({"u":["a",1,null,"b"]})").value("u")), (QStringList{"a", "b"}));
        QCOMPARE(parseContactList(json(R"({"type":"contacts","list":[{"online":true},5]})")).size(), 0);
    }

    // F8 : demande et réponse d'historique, telles que validées pour le protocole.
    void historyMatchesSpec()
    {
        const QDateTime t1(QDate(2026, 12, 2), QTime(14, 5), QTimeZone::UTC);
        const QDateTime t2(QDate(2026, 12, 2), QTime(14, 6), QTimeZone::UTC);
        QCOMPARE(transmit(historyRequest("bob")), json(R"({"type":"history","with":"bob"})"));
        const QJsonObject reply = transmit(historyReply("bob", {{"alice", "bob", "Salut !", t1},
                                                               {"bob", "alice", "Coucou", t2}}));
        QCOMPARE(reply, json(R"({"type":"history","with":"bob","messages":[)"
                             R"({"from":"alice","to":"bob","text":"Salut !","time":"2026-12-02T14:05:00Z"},)"
                             R"({"from":"bob","to":"alice","text":"Coucou","time":"2026-12-02T14:06:00Z"}]})"));

        const QList<HistoryMessage> parsed = parseHistory(reply);
        QCOMPARE(parsed.size(), 2);
        QCOMPARE(parsed[1].from, QStringLiteral("bob"));
        QCOMPARE(parsed[1].time, t2);
        // Éléments incomplets ignorés ; heure illisible remplacée.
        const QList<HistoryMessage> partial = parseHistory(json(
            R"({"messages":[{"from":"a","to":"b"},7,{"from":"a","to":"b","text":"x","time":"hier"}]})"));
        QCOMPARE(partial.size(), 1);
        QVERIFY(partial[0].time.isValid());
    }

    void timeIsAlwaysUtc()
    {
        // 15h05 à Paris (UTC+1 en décembre) = 14h05 UTC.
        const QDateTime paris(QDate(2026, 12, 2), QTime(15, 5, 0, 789), QTimeZone("Europe/Paris"));
        QCOMPARE(formatTime(paris), QStringLiteral("2026-12-02T14:05:00Z"));

        const QDateTime parsed = parseTime("2026-12-02T14:05:00Z");
        QVERIFY(parsed.isValid());
        QCOMPARE(parsed.toUTC().time(), QTime(14, 5));
        QVERIFY(!parseTime("pas une date").isValid());
    }

    void everyErrorCodeHasMessage_data()
    {
        QTest::addColumn<QString>("code");
        for (const QString &code : {ErrorCode::BadFormat, ErrorCode::NotAuthenticated,
                                    ErrorCode::InvalidPseudo, ErrorCode::WeakPassword,
                                    ErrorCode::PseudoTaken, ErrorCode::BadCredentials,
                                    ErrorCode::AlreadyConnected, ErrorCode::UserNotFound,
                                    ErrorCode::UserOffline, ErrorCode::ContactExists,
                                    ErrorCode::SelfContact, ErrorCode::InvalidRoom,
                                    ErrorCode::NotInRoom, ErrorCode::InvalidMessage})
            QTest::newRow(qPrintable(code)) << code;
    }

    void everyErrorCodeHasMessage()
    {
        QFETCH(QString, code);
        QVERIFY(errorMessage(code) != errorMessage("CODE_INCONNU"));
    }
};

QTEST_GUILESS_MAIN(TestProtocol)
#include "tst_protocol.moc"

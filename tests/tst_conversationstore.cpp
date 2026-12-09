#include <QtTest>

#include "ConversationStore.h"

namespace {
const QDateTime T = QDateTime(QDate(2026, 12, 2), QTime(14, 5), QTimeZone::UTC);
}

class TestConversationStore : public QObject
{
    Q_OBJECT

private slots:
    void messagesGoToTheOtherPersonsConversation()
    {
        ConversationStore store;
        store.reset("alice");
        QCOMPARE(store.addPrivateMessage("bob", "alice", "Salut", T), QStringLiteral("bob"));
        QCOMPARE(store.addPrivateMessage("alice", "bob", "Coucou", T), QStringLiteral("bob"));

        const QList<ChatMessage> list = store.messages("bob");
        QCOMPARE(list.size(), 2);
        QVERIFY(!list[0].outgoing);
        QVERIFY(list[1].outgoing);
        QCOMPARE(store.lastMessage("bob"), QStringLiteral("Coucou"));
    }

    // Pseudos uniques sans tenir compte de la casse.
    void conversationKeyIgnoresCase()
    {
        ConversationStore store;
        store.reset("Alice");
        store.addPrivateMessage("Bob", "alice", "1", T);
        store.addPrivateMessage("ALICE", "bob", "2", T); // envoyé par soi, autre casse
        QCOMPARE(store.messages("bob").size(), 2);
        QVERIFY(store.messages("bob")[1].outgoing);
    }

    // F7 : non lus.
    void unreadCountsOnlyIncomingOnInactiveConversation()
    {
        ConversationStore store;
        store.reset("alice");
        QSignalSpy unread(&store, &ConversationStore::unreadChanged);

        store.addPrivateMessage("bob", "alice", "1", T);
        store.addPrivateMessage("bob", "alice", "2", T);
        store.addPrivateMessage("alice", "bob", "réponse", T); // envoyé : ne compte pas
        QCOMPARE(store.unreadCount("bob"), 2);
        QCOMPARE(unread.count(), 2);
        QCOMPARE(unread.last().at(1).toInt(), 2);

        store.setActive("bob");
        QCOMPARE(store.unreadCount("bob"), 0);
        QCOMPARE(unread.last().at(1).toInt(), 0);

        // Conversation ouverte : les nouveaux messages ne sont pas « non lus ».
        store.addPrivateMessage("bob", "alice", "3", T);
        QCOMPARE(store.unreadCount("bob"), 0);

        store.addPrivateMessage("carol", "alice", "hey", T);
        QCOMPARE(store.unreadCount("carol"), 1);
    }

    void messageAddedSignal()
    {
        ConversationStore store;
        store.reset("alice");
        QSignalSpy added(&store, &ConversationStore::messageAdded);
        store.addPrivateMessage("Bob", "alice", "Salut", T);
        QCOMPARE(added.count(), 1);
        QCOMPARE(added.first().at(0).toString(), QStringLiteral("bob")); // identifiant
        QCOMPARE(added.first().at(1).toString(), QStringLiteral("Bob")); // nom affiché
    }

    // Salons : conversation "#salon", séparée des conversations privées.
    void roomMessagesGoToRoomConversation()
    {
        ConversationStore store;
        store.reset("alice");
        QSignalSpy added(&store, &ConversationStore::messageAdded);
        QCOMPARE(store.addRoomMessage("reseau", "bob", "Bonjour", T), QStringLiteral("#reseau"));
        QCOMPARE(store.addRoomMessage("reseau", "alice", "Salut", T), QStringLiteral("#reseau"));
        QCOMPARE(added.first().at(1).toString(), QStringLiteral("#reseau"));

        const QList<ChatMessage> list = store.messages("#reseau");
        QCOMPARE(list.size(), 2);
        QCOMPARE(list[0].from, QStringLiteral("bob"));
        QVERIFY(!list[0].outgoing);
        QVERIFY(list[1].outgoing); // écho de notre propre message
        QVERIFY(store.messages("bob").isEmpty()); // pas mélangé avec le privé
        QCOMPARE(store.unreadCount("#reseau"), 1);
    }

    void forgetRoom()
    {
        ConversationStore store;
        store.reset("alice");
        store.addRoomMessage("reseau", "bob", "Bonjour", T);
        store.setActive("#reseau");
        store.forget("#reseau");
        QVERIFY(store.messages("#reseau").isEmpty());
        QCOMPARE(store.unreadCount("#reseau"), 0);
        QVERIFY(store.active().isEmpty());
    }

    // F8 : l'historique remplace la conversation, sans compter de non-lus.
    void historyReplacesConversation()
    {
        ConversationStore store;
        store.reset("alice");
        store.addPrivateMessage("bob", "alice", "reçu pendant la session", T);
        QCOMPARE(store.unreadCount("bob"), 1);
        QSignalSpy loaded(&store, &ConversationStore::historyLoaded);

        const QList<Protocol::HistoryMessage> history = {
            {"alice", "Bob", "ancien envoyé", T.addDays(-1)},
            {"Bob", "alice", "ancien reçu", T.addDays(-1)},
            {"Bob", "alice", "reçu pendant la session", T},
        };
        store.setHistory("Bob", history);
        QCOMPARE(loaded.count(), 1);
        QCOMPARE(loaded.first().at(0).toString(), QStringLiteral("bob"));

        const QList<ChatMessage> list = store.messages("bob");
        QCOMPARE(list.size(), 3);
        QVERIFY(list[0].outgoing);
        QVERIFY(!list[1].outgoing);
        QCOMPARE(list[2].text, QStringLiteral("reçu pendant la session"));
        QCOMPARE(store.unreadCount("bob"), 1); // inchangé
    }

    void historyRequestedOncePerSession()
    {
        ConversationStore store;
        store.reset("alice");
        QVERIFY(store.takeHistoryRequest("bob"));
        QVERIFY(!store.takeHistoryRequest("bob"));
        QVERIFY(store.takeHistoryRequest("carol"));
        store.reset("alice"); // nouvelle session : on redemande
        QVERIFY(store.takeHistoryRequest("bob"));
    }

    void resetClearsEverything()
    {
        ConversationStore store;
        store.reset("alice");
        store.addPrivateMessage("bob", "alice", "1", T);
        store.setActive("bob");
        store.reset("carol");
        QVERIFY(store.messages("bob").isEmpty());
        QVERIFY(store.active().isEmpty());
    }
};

QTEST_GUILESS_MAIN(TestConversationStore)
#include "tst_conversationstore.moc"

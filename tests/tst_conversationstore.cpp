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

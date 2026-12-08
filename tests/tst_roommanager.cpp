#include <QtTest>

#include "RoomManager.h"

// RoomManager seul, sans réseau : entrée, sortie, membres, salon vide supprimé.
class TestRoomManager : public QObject
{
    Q_OBJECT

private slots:
    void joinCreatesRoom()
    {
        RoomManager rooms;
        QVERIFY(!rooms.exists("reseau"));
        QVERIFY(rooms.join("reseau", "alice"));
        QVERIFY(rooms.exists("reseau"));
        QVERIFY(rooms.isMember("reseau", "alice"));
        QCOMPARE(rooms.roomCount(), 1);
    }

    void membersKeepArrivalOrder()
    {
        RoomManager rooms;
        rooms.join("reseau", "carol");
        rooms.join("reseau", "alice");
        rooms.join("reseau", "bob");
        QCOMPARE(rooms.members("reseau"), (QStringList{"carol", "alice", "bob"}));
    }

    void joinTwiceRefused()
    {
        RoomManager rooms;
        QVERIFY(rooms.join("reseau", "alice"));
        QVERIFY(!rooms.join("reseau", "alice"));
        QCOMPARE(rooms.members("reseau").size(), 1);
    }

    void leaveRemovesMemberAndEmptyRoom()
    {
        RoomManager rooms;
        rooms.join("reseau", "alice");
        rooms.join("reseau", "bob");
        QVERIFY(rooms.leave("reseau", "alice"));
        QCOMPARE(rooms.members("reseau"), QStringList{"bob"});
        QVERIFY(!rooms.leave("reseau", "alice")); // plus membre
        QVERIFY(rooms.leave("reseau", "bob"));
        QVERIFY(!rooms.exists("reseau"));
        QCOMPARE(rooms.roomCount(), 0);
    }

    void leaveUnknownRoom()
    {
        RoomManager rooms;
        QVERIFY(!rooms.leave("inconnu", "alice"));
        QCOMPARE(rooms.roomCount(), 0); // la vérification ne crée pas de salon
        QVERIFY(!rooms.isMember("inconnu", "alice"));
        QCOMPARE(rooms.roomCount(), 0);
    }

    void leaveAllOnDisconnect()
    {
        RoomManager rooms;
        rooms.join("reseau", "alice");
        rooms.join("projet", "alice");
        rooms.join("projet", "bob");
        rooms.join("cuisine", "bob");
        QCOMPARE(rooms.roomsOf("alice"), (QStringList{"projet", "reseau"}));
        QCOMPARE(rooms.leaveAll("alice"), (QStringList{"projet", "reseau"}));
        QVERIFY(!rooms.exists("reseau"));
        QCOMPARE(rooms.members("projet"), QStringList{"bob"});
        QCOMPARE(rooms.roomsOf("alice"), QStringList());
        QCOMPARE(rooms.roomCount(), 2);
    }
};

QTEST_APPLESS_MAIN(TestRoomManager)
#include "tst_roommanager.moc"

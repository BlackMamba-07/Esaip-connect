#include <QtTest>

#include "LineBuffer.h"

using Lines = QList<QByteArray>;

class TestLineBuffer : public QObject
{
    Q_OBJECT

private slots:
    void singleCompleteLine()
    {
        LineBuffer buffer;
        buffer.append("{\"type\":\"quit\"}\n");
        QCOMPARE(buffer.takeLines(), Lines{"{\"type\":\"quit\"}"});
        QCOMPARE(buffer.takeLines(), Lines{});
    }

    void incompleteLineWaits()
    {
        LineBuffer buffer;
        buffer.append("{\"type\":");
        QCOMPARE(buffer.takeLines(), Lines{});
        buffer.append("\"quit\"}\n");
        QCOMPARE(buffer.takeLines(), Lines{"{\"type\":\"quit\"}"});
    }

    // Ligne coupée : le pire cas, un octet par lecture réseau.
    void lineCutByteByByte()
    {
        const QByteArray message = R"({"type":"room_msg","room":"reseau","text":"Bonjour"})";
        LineBuffer buffer;
        Lines received;
        for (char c : message + '\n') {
            buffer.append(QByteArray(1, c));
            received += buffer.takeLines();
        }
        QCOMPARE(received, Lines{message});
    }

    // Lignes collées : plusieurs messages arrivent dans la même lecture.
    void threeLinesGluedTogether()
    {
        LineBuffer buffer;
        buffer.append("{\"a\":1}\n{\"b\":2}\n{\"c\":3}\n");
        QCOMPARE(buffer.takeLines(), (Lines{"{\"a\":1}", "{\"b\":2}", "{\"c\":3}"}));
    }

    // Collées et coupées à la fois : une ligne et demie, puis la fin.
    void gluedAndCut()
    {
        LineBuffer buffer;
        buffer.append("{\"a\":1}\n{\"b\"");
        QCOMPARE(buffer.takeLines(), Lines{"{\"a\":1}"});
        buffer.append(":2}\n{\"c\":3}\n");
        QCOMPARE(buffer.takeLines(), (Lines{"{\"b\":2}", "{\"c\":3}"}));
    }

    void crlfIsStripped()
    {
        LineBuffer buffer;
        buffer.append("{\"a\":1}\r\n");
        QCOMPARE(buffer.takeLines(), Lines{"{\"a\":1}"});
    }

    void emptyLinesAreIgnored()
    {
        LineBuffer buffer;
        buffer.append("\n\r\n{\"a\":1}\n\n");
        QCOMPARE(buffer.takeLines(), Lines{"{\"a\":1}"});
    }

    // Un caractère UTF-8 sur deux octets, coupé entre deux lectures.
    void utf8CharacterCutInTwo()
    {
        const QByteArray e = QStringLiteral("é").toUtf8();
        QCOMPARE(e.size(), 2);
        LineBuffer buffer;
        buffer.append("caf" + e.left(1));
        QCOMPARE(buffer.takeLines(), Lines{});
        buffer.append(e.mid(1) + "\n");
        const Lines lines = buffer.takeLines();
        QCOMPARE(lines.size(), 1);
        QCOMPARE(QString::fromUtf8(lines.first()), QStringLiteral("café"));
    }

    void lineAtMaxSizeIsAccepted()
    {
        LineBuffer buffer; // taille par défaut : 16 Ko
        const QByteArray line(Protocol::MaxLineSize, 'x');
        buffer.append(line + "\n");
        QCOMPARE(buffer.takeLines(), Lines{line});
        QVERIFY(!buffer.hasOverflow());
    }

    void completeLineTooLongOverflows()
    {
        LineBuffer buffer;
        buffer.append("{\"a\":1}\n" + QByteArray(Protocol::MaxLineSize + 1, 'x') + "\n{\"b\":2}\n");
        // La ligne valide qui précède est rendue, rien après la ligne fautive.
        QCOMPARE(buffer.takeLines(), Lines{"{\"a\":1}"});
        QVERIFY(buffer.hasOverflow());
    }

    // Un client qui envoie sans jamais mettre de '\n' est coupé dès 16 Ko,
    // sans attendre la fin de sa ligne.
    void pendingDataTooLongOverflows()
    {
        LineBuffer buffer(10);
        buffer.append("0123456789");
        QCOMPARE(buffer.takeLines(), Lines{});
        QVERIFY(!buffer.hasOverflow());
        buffer.append("A");
        QCOMPARE(buffer.takeLines(), Lines{});
        QVERIFY(buffer.hasOverflow());
    }

    void nothingIsReturnedAfterOverflow()
    {
        LineBuffer buffer(10);
        buffer.append("01234567890\n");
        buffer.takeLines();
        QVERIFY(buffer.hasOverflow());
        buffer.append("{\"a\":1}\n");
        QCOMPARE(buffer.takeLines(), Lines{});
    }

    void clearResetsOverflow()
    {
        LineBuffer buffer(10);
        buffer.append("01234567890\n");
        buffer.takeLines();
        buffer.clear();
        QVERIFY(!buffer.hasOverflow());
        buffer.append("ok\n");
        QCOMPARE(buffer.takeLines(), Lines{"ok"});
    }
};

QTEST_GUILESS_MAIN(TestLineBuffer)
#include "tst_linebuffer.moc"

#include <QtTest>

#include "Protocol.h"

// Phase 0 : vérifie seulement que la bibliothèque common est bien liée.
// Les vrais tests d'encodage / décodage arrivent en phase 1.
class TestProtocol : public QObject
{
    Q_OBJECT

private slots:
    void constants()
    {
        QCOMPARE(Protocol::DefaultPort, quint16(5050));
        QCOMPARE(Protocol::MaxLineSize, 16384);
        QCOMPARE(Protocol::applicationName(), QStringLiteral("ESAIP Connect"));
    }
};

QTEST_GUILESS_MAIN(TestProtocol)
#include "tst_protocol.moc"

#include <QtTest>

#include "PasswordHasher.h"

class TestPassword : public QObject
{
    Q_OBJECT

private slots:
    void saltIsRandomAnd16Bytes()
    {
        const QByteArray a = PasswordHasher::makeSalt();
        const QByteArray b = PasswordHasher::makeSalt();
        QCOMPARE(a.size(), 16);
        QCOMPARE(b.size(), 16);
        QVERIFY(a != b);
    }

    // Valeur de référence calculée indépendamment de Qt, avec Python :
    // hashlib.pbkdf2_hmac('sha256', b'motdepasse', b'0123456789abcdef', 100000, 32)
    // Ce test prouve qu'on utilise bien SHA-256, 100 000 itérations et 32 octets.
    void deriveMatchesReferenceVector()
    {
        const QByteArray hash = PasswordHasher::derive("motdepasse", "0123456789abcdef");
        QCOMPARE(hash.size(), 32);
        QCOMPARE(hash.toHex(),
                 QByteArray("4023de02d7159d5f4b8d3491bb1d0214de447cb782f927bee2c5fa81e8e4d885"));
    }

    void sameSaltSameHash()
    {
        const QByteArray salt = PasswordHasher::makeSalt();
        QCOMPARE(PasswordHasher::derive("secret123", salt), PasswordHasher::derive("secret123", salt));
    }

    // Deux utilisateurs avec le même mot de passe n'ont pas la même empreinte.
    void differentSaltDifferentHash()
    {
        QVERIFY(PasswordHasher::derive("secret123", PasswordHasher::makeSalt())
                != PasswordHasher::derive("secret123", PasswordHasher::makeSalt()));
    }

    void verifyAcceptsGoodPasswordOnly()
    {
        const QByteArray salt = PasswordHasher::makeSalt();
        const QByteArray hash = PasswordHasher::derive("motdepasse", salt);
        QVERIFY(PasswordHasher::verify("motdepasse", salt, hash));
        QVERIFY(!PasswordHasher::verify("motdepassE", salt, hash));
        QVERIFY(!PasswordHasher::verify("", salt, hash));
    }

    void constantTimeEquals()
    {
        QVERIFY(PasswordHasher::constantTimeEquals("abc", "abc"));
        QVERIFY(!PasswordHasher::constantTimeEquals("abc", "abd"));
        QVERIFY(!PasswordHasher::constantTimeEquals("abc", "abcd"));
        QVERIFY(PasswordHasher::constantTimeEquals("", ""));
    }
};

QTEST_GUILESS_MAIN(TestPassword)
#include "tst_password.moc"

#include <QtTest>

#include "Validation.h"

using namespace Validation;

// Tests pilotés par les données : chaque ligne du tableau _data()
// est un cas exécuté par la fonction de test du même nom.
class TestValidation : public QObject
{
    Q_OBJECT

private slots:
    void pseudo_data()
    {
        QTest::addColumn<QString>("pseudo");
        QTest::addColumn<bool>("valid");
        QTest::newRow("simple") << "alice" << true;
        QTest::newRow("majuscules chiffres _") << "Bob_42" << true;
        QTest::newRow("tiret, 3 caractères") << "a-b" << true;
        QTest::newRow("20 caractères") << QString(20, 'a') << true;
        QTest::newRow("vide") << "" << false;
        QTest::newRow("2 caractères") << "ab" << false;
        QTest::newRow("21 caractères") << QString(21, 'a') << false;
        QTest::newRow("espace") << "al ice" << false;
        QTest::newRow("accent") << "élodie" << false;
        QTest::newRow("ponctuation") << "alice!" << false;
        QTest::newRow("retour à la ligne") << "alice\n" << false;
    }

    void pseudo()
    {
        QFETCH(QString, pseudo);
        QFETCH(bool, valid);
        QCOMPARE(isValidPseudo(pseudo), valid);
    }

    void password_data()
    {
        QTest::addColumn<QString>("password");
        QTest::addColumn<bool>("valid");
        QTest::newRow("8 caractères") << "12345678" << true;
        QTest::newRow("long avec accents") << "mot de passe très long" << true;
        QTest::newRow("7 caractères") << "1234567" << false;
        QTest::newRow("vide") << "" << false;
    }

    void password()
    {
        QFETCH(QString, password);
        QFETCH(bool, valid);
        QCOMPARE(isValidPassword(password), valid);
    }

    void roomName_data()
    {
        QTest::addColumn<QString>("room");
        QTest::addColumn<bool>("valid");
        QTest::newRow("simple") << "reseau" << true;
        QTest::newRow("majuscules acceptées") << "Reseau_2" << true;
        QTest::newRow("2 caractères") << "ab" << true;
        QTest::newRow("30 caractères") << QString(30, 'r') << true;
        QTest::newRow("1 caractère") << "r" << false;
        QTest::newRow("31 caractères") << QString(31, 'r') << false;
        QTest::newRow("accent") << "réseau" << false;
        QTest::newRow("espace") << "mon salon" << false;
        QTest::newRow("dièse") << "#reseau" << false;
    }

    void roomName()
    {
        QFETCH(QString, room);
        QFETCH(bool, valid);
        QCOMPARE(isValidRoomName(room), valid);
    }

    void roomNameIsLowercased()
    {
        QCOMPARE(normalizeRoomName("Reseau_2"), QStringLiteral("reseau_2"));
        QCOMPARE(normalizeRoomName("reseau"), QStringLiteral("reseau"));
    }

    void message_data()
    {
        QTest::addColumn<QString>("text");
        QTest::addColumn<bool>("valid");
        QTest::newRow("simple") << "Salut !" << true;
        QTest::newRow("espaces autour") << "  x  " << true;
        QTest::newRow("plusieurs lignes") << "ligne 1\nligne 2" << true;
        QTest::newRow("2000 caractères") << QString(2000, 'a') << true;
        QTest::newRow("vide") << "" << false;
        QTest::newRow("que des blancs") << " \n\t " << false;
        QTest::newRow("2001 caractères") << QString(2001, 'a') << false;
    }

    void message()
    {
        QFETCH(QString, text);
        QFETCH(bool, valid);
        QCOMPARE(isValidMessage(text), valid);
    }
};

QTEST_GUILESS_MAIN(TestValidation)
#include "tst_validation.moc"

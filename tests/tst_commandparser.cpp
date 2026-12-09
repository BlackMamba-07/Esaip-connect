#include <QtTest>

#include "CommandParser.h"

using Type = Command::Type;
Q_DECLARE_METATYPE(Command::Type)

class TestCommandParser : public QObject
{
    Q_OBJECT

private slots:
    void parse_data()
    {
        QTest::addColumn<QString>("input");
        QTest::addColumn<Command::Type>("type");
        QTest::addColumn<QString>("target");
        QTest::addColumn<QString>("text");

        QTest::newRow("vide") << "" << Type::Empty << "" << "";
        QTest::newRow("blancs") << "   " << Type::Empty << "" << "";
        QTest::newRow("texte") << "Salut !" << Type::Text << "" << "Salut !";
        QTest::newRow("texte rogné") << "  Salut  " << Type::Text << "" << "Salut";
        QTest::newRow("msg") << "/msg bob Salut toi" << Type::PrivateMessage << "bob" << "Salut toi";
        QTest::newRow("msg espaces") << "  /msg   bob    Salut  " << Type::PrivateMessage << "bob" << "Salut";
        QTest::newRow("MSG majuscules") << "/MSG bob hey" << Type::PrivateMessage << "bob" << "hey";
        QTest::newRow("msg sans texte") << "/msg bob" << Type::Invalid << "" << "Usage : /msg pseudo texte";
        QTest::newRow("msg seul") << "/msg" << Type::Invalid << "" << "Usage : /msg pseudo texte";
        QTest::newRow("join") << "/join reseau" << Type::Join << "reseau" << "";
        QTest::newRow("join sans salon") << "/join" << Type::Invalid << "" << "Usage : /join salon";
        QTest::newRow("join deux mots") << "/join mon salon" << Type::Invalid << "" << "Usage : /join salon";
        QTest::newRow("leave") << "/leave reseau" << Type::Leave << "reseau" << "";
        QTest::newRow("leave majuscules") << "/LEAVE Reseau" << Type::Leave << "Reseau" << "";
        QTest::newRow("leave sans salon") << "/leave" << Type::Invalid << "" << "Usage : /leave salon";
        QTest::newRow("leave deux mots") << "/leave a b" << Type::Invalid << "" << "Usage : /leave salon";
        QTest::newRow("quit") << "/quit" << Type::Quit << "" << "";
        QTest::newRow("help") << "/help" << Type::Help << "" << "";
        QTest::newRow("aide") << "/aide" << Type::Help << "" << "";
        QTest::newRow("inconnue") << "/danse vite" << Type::Help << "/danse" << "";
        QTest::newRow("barre seule") << "/" << Type::Help << "/" << "";
    }

    void parse()
    {
        QFETCH(QString, input);
        QFETCH(Command::Type, type);
        QFETCH(QString, target);
        QFETCH(QString, text);

        const Command command = CommandParser::parse(input);
        QCOMPARE(command.type, type);
        QCOMPARE(command.target, target);
        QCOMPARE(command.text, text);
    }

    void helpListsAllCommands()
    {
        const QString help = CommandParser::helpText();
        for (const char *name : {"/msg", "/join", "/leave", "/quit", "/help"})
            QVERIFY2(help.contains(name), name);
    }
};

QTEST_GUILESS_MAIN(TestCommandParser)
#include "tst_commandparser.moc"

#include <QtTest>

#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QLoggingCategory>
#include <QPushButton>
#include <QSpinBox>

#include <memory>

#include "ChatServer.h"
#include "ChatView.h"
#include "ContactListWidget.h"
#include "Database.h"
#include "LoginWindow.h"
#include "MainWindow.h"
#include "MessageBubble.h"
#include "NetworkClient.h"
#include "Protocol.h"

using namespace Protocol;

namespace {
constexpr int TimeoutMs = 8000;

// Un utilisateur : sa connexion réseau et sa fenêtre principale.
struct User
{
    std::unique_ptr<NetworkClient> client = std::make_unique<NetworkClient>();
    std::unique_ptr<MainWindow> window = std::make_unique<MainWindow>(client.get());

    template<typename T>
    T *child(const char *name) { return window->findChild<T *>(name); }
    ContactListWidget *contacts() { return window->findChild<ContactListWidget *>(); }
};

// Connecte, inscrit et (si demandé) authentifie, en attendant chaque réponse.
bool signIn(User &user, quint16 port, const QString &pseudo, bool login = true)
{
    QSignalSpy connected(user.client.get(), &NetworkClient::connected);
    QSignalSpy succeeded(user.client.get(), &NetworkClient::requestSucceeded);
    user.client->connectToServer("127.0.0.1", port);
    if (!connected.wait(TimeoutMs))
        return false;
    user.client->registerAccount(pseudo, "motdepasse");
    if (!succeeded.wait(TimeoutMs))
        return false;
    if (!login)
        return true;
    user.window->setCurrentUser(pseudo);
    user.window->show();
    user.client->login(pseudo, "motdepasse");
    return succeeded.wait(TimeoutMs);
}
} // namespace

// Fenêtre principale pilotée au clavier et à la souris, avec deux vrais
// clients face à un vrai serveur (hors écran : QT_QPA_PLATFORM=offscreen).
class TestMainWindow : public QObject
{
    Q_OBJECT

private:
    std::unique_ptr<Database> m_db;
    std::unique_ptr<ChatServer> m_server;

    quint16 port() const { return m_server->serverPort(); }

    // Alice cherche "bo" dans l'interface et ajoute le premier résultat.
    bool addContactThroughUi(User &user, const QString &search, const QString &expected)
    {
        QTest::keyClicks(user.child<QLineEdit>("searchEdit"), search);
        auto *results = user.child<QListWidget>("searchResults");
        if (!QTest::qWaitFor([&] { return results->count() > 0; }, TimeoutMs))
            return false;
        if (results->item(0)->text() != expected)
            return false;
        results->setCurrentRow(0);
        QTest::mouseClick(user.child<QPushButton>("addContactButton"), Qt::LeftButton);
        return QTest::qWaitFor([&] { return user.contacts()->contains(expected); }, TimeoutMs);
    }

    // Remplit le champ de saisie puis appuie sur Entrée. (QTest::keyClicks ne
    // sait simuler que des touches ASCII : impossible avec « là » ou « é ».)
    static void typeAndSend(User &user, const QString &text)
    {
        auto *input = user.child<QLineEdit>("messageEdit");
        input->setText(text);
        QTest::keyClick(input, Qt::Key_Return);
    }

    static QList<MessageBubble *> bubbles(User &user)
    {
        return user.window->findChildren<MessageBubble *>();
    }

private slots:
    void initTestCase()
    {
        QLoggingCategory::setFilterRules("default.info=false");
    }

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

    void minimumSize()
    {
        User alice;
        QCOMPARE(alice.window->minimumSize(), QSize(800, 550));
    }

    // Critère de fin de phase 4, vérifié dans l'interface.
    void statusUpdatedBetweenTwoClients()
    {
        User alice;
        User bob;
        QVERIFY(signIn(bob, port(), "bob", false)); // compte créé, pas encore connecté
        QVERIFY(signIn(alice, port(), "alice"));

        QVERIFY(addContactThroughUi(alice, "bo", "bob"));
        QVERIFY(!alice.contacts()->isOnline("bob"));
        QVERIFY(alice.child<QLabel>("sidebarMessage")->text().contains("bob"));

        // Bob se connecte : la pastille d'Alice passe au vert.
        QSignalSpy succeeded(bob.client.get(), &NetworkClient::requestSucceeded);
        bob.client->login("bob", "motdepasse");
        QVERIFY(succeeded.wait(TimeoutMs));
        QTRY_VERIFY_WITH_TIMEOUT(alice.contacts()->isOnline("bob"), TimeoutMs);

        // Bob se déconnecte proprement : hors ligne.
        bob.client->disconnectFromServer();
        QTRY_VERIFY_WITH_TIMEOUT(!alice.contacts()->isOnline("bob"), TimeoutMs);
    }

    // Fermeture brutale du programme de Bob : Alice voit aussi « hors ligne ».
    void abruptCloseShowsOffline()
    {
        User alice;
        auto bob = std::make_unique<User>();
        QVERIFY(signIn(*bob, port(), "bob"));
        QVERIFY(signIn(alice, port(), "alice"));
        QVERIFY(addContactThroughUi(alice, "bob", "bob"));
        QVERIFY(alice.contacts()->isOnline("bob"));

        bob.reset(); // le socket est détruit sans "quit"
        QTRY_VERIFY_WITH_TIMEOUT(!alice.contacts()->isOnline("bob"), TimeoutMs);
    }

    // À la connexion suivante, la liste des contacts est rechargée avec les statuts.
    void contactsReloadedAtLogin()
    {
        User bob;
        QVERIFY(signIn(bob, port(), "bob"));
        {
            User alice;
            QVERIFY(signIn(alice, port(), "alice"));
            QVERIFY(addContactThroughUi(alice, "bo", "bob"));
            alice.client->disconnectFromServer();
            QTRY_VERIFY_WITH_TIMEOUT(!m_server->isOnline("alice"), TimeoutMs);
        }
        User alice;
        QSignalSpy connected(alice.client.get(), &NetworkClient::connected);
        QSignalSpy succeeded(alice.client.get(), &NetworkClient::requestSucceeded);
        alice.client->connectToServer("127.0.0.1", port());
        QVERIFY(connected.wait(TimeoutMs));
        alice.window->setCurrentUser("alice");
        alice.client->login("alice", "motdepasse");
        QVERIFY(succeeded.wait(TimeoutMs));
        QTRY_VERIFY_WITH_TIMEOUT(alice.contacts()->contains("bob"), TimeoutMs);
        QVERIFY(alice.contacts()->isOnline("bob"));
    }

    void addExistingContactShowsError()
    {
        User bob;
        User alice;
        QVERIFY(signIn(bob, port(), "bob", false));
        QVERIFY(signIn(alice, port(), "alice"));
        QVERIFY(addContactThroughUi(alice, "bo", "bob"));

        QTest::keyClicks(alice.child<QLineEdit>("searchEdit"), "bob");
        auto *results = alice.child<QListWidget>("searchResults");
        QTRY_VERIFY_WITH_TIMEOUT(results->count() > 0, TimeoutMs);
        results->setCurrentRow(0);
        QTest::mouseClick(alice.child<QPushButton>("addContactButton"), Qt::LeftButton);
        auto *message = alice.child<QLabel>("sidebarMessage");
        QTRY_COMPARE_WITH_TIMEOUT(message->text(), errorMessage(ErrorCode::ContactExists), TimeoutMs);
    }

    void searchWithoutResult()
    {
        User alice;
        QVERIFY(signIn(alice, port(), "alice"));
        QTest::keyClicks(alice.child<QLineEdit>("searchEdit"), "personne");
        auto *message = alice.child<QLabel>("sidebarMessage");
        QTRY_COMPARE_WITH_TIMEOUT(message->text(), QStringLiteral("Aucun utilisateur trouvé."), TimeoutMs);
    }

    // --- Phase 5 : messages privés dans l'interface ---

    // Alice écrit à Bob depuis l'interface : bulle chez Alice (écho), conversation
    // et compteur de non-lus chez Bob, qui n'a pas Alice en contact.
    void privateMessageThroughUi()
    {
        User alice;
        User bob;
        QVERIFY(signIn(bob, port(), "bob"));
        QVERIFY(signIn(alice, port(), "alice"));
        QVERIFY(addContactThroughUi(alice, "bo", "bob"));

        alice.contacts()->select("bob");
        typeAndSend(alice, "Bonjour Bob");
        QTRY_COMPARE_WITH_TIMEOUT(bubbles(alice).size(), 1, TimeoutMs);
        QVERIFY(bubbles(alice).first()->isOutgoing());

        // Chez Bob : ligne « alice » créée, aperçu et 1 non lu.
        QTRY_VERIFY_WITH_TIMEOUT(bob.contacts()->contains("alice"), TimeoutMs);
        QCOMPARE(bob.contacts()->unread("alice"), 1);
        QCOMPARE(bubbles(bob).size(), 0); // conversation pas encore ouverte

        typeAndSend(alice, "Tu es là ?");
        QTRY_COMPARE_WITH_TIMEOUT(bob.contacts()->unread("alice"), 2, TimeoutMs);

        // Bob ouvre la conversation : non-lus à zéro, deux bulles reçues.
        bob.contacts()->select("alice");
        QCOMPARE(bob.contacts()->unread("alice"), 0);
        QCOMPARE(bubbles(bob).size(), 2);
        QVERIFY(!bubbles(bob).first()->isOutgoing());
        QCOMPARE(bubbles(bob).last()->text(), QStringLiteral("Tu es là ?"));

        // Conversation ouverte : un nouveau message s'affiche sans compter comme non lu.
        typeAndSend(alice, "Super");
        QTRY_COMPARE_WITH_TIMEOUT(bubbles(bob).size(), 3, TimeoutMs);
        QCOMPARE(bob.contacts()->unread("alice"), 0);
    }

    // /msg sans conversation ouverte : le message part et la conversation s'ouvre.
    void msgCommandOpensConversation()
    {
        User alice;
        User bob;
        QVERIFY(signIn(bob, port(), "bob"));
        QVERIFY(signIn(alice, port(), "alice"));
        typeAndSend(alice, "/msg bob Coucou par commande");
        QTRY_COMPARE_WITH_TIMEOUT(alice.contacts()->currentPseudo(), QStringLiteral("bob"), TimeoutMs);
        QCOMPARE(bubbles(alice).size(), 1);
        QCOMPARE(bubbles(alice).first()->text(), QStringLiteral("Coucou par commande"));
        QTRY_COMPARE_WITH_TIMEOUT(bob.contacts()->unread("alice"), 1, TimeoutMs);
    }

    void offlineRecipientShowsNotice()
    {
        User alice;
        User bob;
        QVERIFY(signIn(bob, port(), "bob", false)); // existe mais hors ligne
        QVERIFY(signIn(alice, port(), "alice"));
        QVERIFY(addContactThroughUi(alice, "bo", "bob"));
        alice.contacts()->select("bob");
        typeAndSend(alice, "Tu es là ?");
        auto *notice = alice.child<QLabel>("chatNotice");
        QTRY_COMPARE_WITH_TIMEOUT(notice->text(), errorMessage(ErrorCode::UserOffline), TimeoutMs);
        QCOMPARE(bubbles(alice).size(), 0);
    }

    // Le texte des utilisateurs n'est jamais interprété comme du HTML.
    void htmlIsShownAsPlainText()
    {
        User alice;
        User bob;
        QVERIFY(signIn(bob, port(), "bob"));
        QVERIFY(signIn(alice, port(), "alice"));
        typeAndSend(alice, "/msg bob <b>gras</b> <img src=x>");
        QTRY_COMPARE_WITH_TIMEOUT(bubbles(alice).size(), 1, TimeoutMs);
        auto *label = bubbles(alice).first()->findChild<QLabel *>("bubbleText");
        QCOMPARE(label->textFormat(), Qt::PlainText);
        QCOMPARE(label->text(), QStringLiteral("<b>gras</b> <img src=x>"));
    }

    void quitCommandLogsOut()
    {
        User alice;
        QVERIFY(signIn(alice, port(), "alice"));
        QSignalSpy logout(alice.window.get(), &MainWindow::logoutRequested);
        typeAndSend(alice, "/quit");
        QCOMPARE(logout.count(), 1);
    }

    void unknownCommandShowsHelp()
    {
        User alice;
        QVERIFY(signIn(alice, port(), "alice"));
        typeAndSend(alice, "/danse");
        const QString notice = alice.child<QLabel>("chatNotice")->text();
        QVERIFY(notice.contains("Commande inconnue : /danse"));
        QVERIFY(notice.contains("/msg pseudo texte"));
    }

    void textWithoutConversationShowsHint()
    {
        User alice;
        QVERIFY(signIn(alice, port(), "alice"));
        typeAndSend(alice, "Bonjour ?");
        QVERIFY(alice.child<QLabel>("chatNotice")->text().contains("/msg"));
    }

    // Sélection d'un contact : l'en-tête suit son statut en direct.
    void headerFollowsStatus()
    {
        User alice;
        auto bob = std::make_unique<User>();
        QVERIFY(signIn(*bob, port(), "bob"));
        QVERIFY(signIn(alice, port(), "alice"));
        QVERIFY(addContactThroughUi(alice, "bo", "bob"));

        alice.contacts()->setCurrentRow(0);
        auto *title = alice.child<QLabel>("chatTitle");
        auto *status = alice.child<QLabel>("chatStatus");
        QCOMPARE(title->text(), QStringLiteral("bob"));
        QCOMPARE(status->text(), QStringLiteral("En ligne"));
        bob.reset();
        QTRY_COMPARE_WITH_TIMEOUT(status->text(), QStringLiteral("Hors ligne"), TimeoutMs);
    }

    // --- Phase 6 : salons ---

    // Trois fenêtres dans un salon : /join, bouton « Rejoindre un salon »,
    // nom en majuscules ; un message arrive chez tous, avec le nom de l'expéditeur.
    void threeClientsChatInRoom()
    {
        User alice;
        User bob;
        User carol;
        QVERIFY(signIn(alice, port(), "alice"));
        QVERIFY(signIn(bob, port(), "bob"));
        QVERIFY(signIn(carol, port(), "carol"));

        typeAndSend(alice, "/join reseau");
        QTRY_COMPARE_WITH_TIMEOUT(alice.contacts()->currentPseudo(), QStringLiteral("#reseau"), TimeoutMs);
        QCOMPARE(alice.child<QLabel>("chatTitle")->text(), QStringLiteral("#reseau"));
        QVERIFY(alice.child<QPushButton>("leaveRoomButton")->isVisible());

        // Bob passe par le bouton : la boîte de dialogue est remplie puis validée.
        QTimer::singleShot(0, [] {
            auto *dialog = qobject_cast<QInputDialog *>(QApplication::activeModalWidget());
            QVERIFY(dialog);
            dialog->setTextValue("reseau");
            dialog->accept();
        });
        QTest::mouseClick(bob.child<QPushButton>("joinRoomButton"), Qt::LeftButton);
        QTRY_COMPARE_WITH_TIMEOUT(bob.contacts()->currentPseudo(), QStringLiteral("#reseau"), TimeoutMs);

        typeAndSend(carol, "/join RESEAU");
        QTRY_COMPARE_WITH_TIMEOUT(carol.contacts()->currentPseudo(), QStringLiteral("#reseau"), TimeoutMs);

        // L'en-tête d'Alice suit les arrivées.
        auto *status = alice.child<QLabel>("chatStatus");
        QTRY_COMPARE_WITH_TIMEOUT(status->text(), QStringLiteral("3 membres : alice, bob, carol"), TimeoutMs);

        typeAndSend(bob, "Bonjour le salon");
        for (User *u : {&alice, &bob, &carol})
            QTRY_COMPARE_WITH_TIMEOUT(bubbles(*u).size(), 1, TimeoutMs);
        QVERIFY(bubbles(bob).first()->isOutgoing());
        QVERIFY(!bubbles(alice).first()->isOutgoing());
        // Bulle reçue dans un salon : le nom de l'expéditeur est affiché.
        auto *sender = bubbles(alice).first()->findChild<QLabel *>("bubbleSender");
        QVERIFY(sender);
        QCOMPARE(sender->text(), QStringLiteral("bob"));
        QVERIFY(!bubbles(bob).first()->findChild<QLabel *>("bubbleSender"));
    }

    // Quitter : la ligne disparaît chez celui qui part, les autres voient le départ.
    void leaveRoomButton()
    {
        User alice;
        User bob;
        QVERIFY(signIn(alice, port(), "alice"));
        QVERIFY(signIn(bob, port(), "bob"));
        typeAndSend(alice, "/join reseau");
        QTRY_COMPARE_WITH_TIMEOUT(alice.contacts()->currentPseudo(), QStringLiteral("#reseau"), TimeoutMs);
        typeAndSend(bob, "/join reseau");
        auto *status = alice.child<QLabel>("chatStatus");
        QTRY_COMPARE_WITH_TIMEOUT(status->text(), QStringLiteral("2 membres : alice, bob"), TimeoutMs);
        QTRY_COMPARE_WITH_TIMEOUT(bob.contacts()->currentPseudo(), QStringLiteral("#reseau"), TimeoutMs);

        QTest::mouseClick(bob.child<QPushButton>("leaveRoomButton"), Qt::LeftButton);
        QTRY_VERIFY_WITH_TIMEOUT(!bob.contacts()->contains("#reseau"), TimeoutMs);
        QVERIFY(bob.child<QWidget>("chatHeader")->isHidden()); // retour à l'écran d'accueil
        QTRY_COMPARE_WITH_TIMEOUT(status->text(), QStringLiteral("1 membre : alice"), TimeoutMs);
    }

    // Message reçu dans un salon non affiché : compteur de non-lus et aperçu.
    void roomUnreadAndPreview()
    {
        User alice;
        User bob;
        QVERIFY(signIn(alice, port(), "alice"));
        QVERIFY(signIn(bob, port(), "bob"));
        QVERIFY(addContactThroughUi(alice, "bo", "bob"));
        typeAndSend(alice, "/join reseau");
        QTRY_COMPARE_WITH_TIMEOUT(alice.contacts()->currentPseudo(), QStringLiteral("#reseau"), TimeoutMs);
        typeAndSend(bob, "/join reseau");
        QTRY_COMPARE_WITH_TIMEOUT(bob.contacts()->currentPseudo(), QStringLiteral("#reseau"), TimeoutMs);
        QTRY_COMPARE_WITH_TIMEOUT(alice.child<QLabel>("chatStatus")->text(),
                                  QStringLiteral("2 membres : alice, bob"), TimeoutMs);

        alice.contacts()->select("bob"); // Alice regarde ailleurs
        typeAndSend(bob, "Quelqu'un ?");
        QTRY_COMPARE_WITH_TIMEOUT(alice.contacts()->unread("#reseau"), 1, TimeoutMs);
        alice.contacts()->select("#reseau");
        QCOMPARE(alice.contacts()->unread("#reseau"), 0);
        QCOMPARE(bubbles(alice).size(), 1);
    }

    // --- F8 : historique ---

    // Alice écrit à Bob, se déconnecte, revient (nouvelle fenêtre) :
    // en ouvrant la conversation, elle retrouve ses messages.
    void historyShownAfterReconnect()
    {
        User bob;
        QVERIFY(signIn(bob, port(), "bob"));
        {
            User alice;
            QVERIFY(signIn(alice, port(), "alice"));
            QVERIFY(addContactThroughUi(alice, "bo", "bob"));
            alice.contacts()->select("bob");
            typeAndSend(alice, "Message à retrouver");
            QTRY_COMPARE_WITH_TIMEOUT(bubbles(alice).size(), 1, TimeoutMs);
            QTRY_COMPARE_WITH_TIMEOUT(bob.contacts()->unread("alice"), 1, TimeoutMs);
            alice.client->disconnectFromServer();
            QTRY_COMPARE_WITH_TIMEOUT(m_server->onlineCount(), 1, TimeoutMs);
        }

        User alice; // nouvelle session : la mémoire du client est vide
        QSignalSpy connected(alice.client.get(), &NetworkClient::connected);
        QSignalSpy contacts(alice.client.get(), &NetworkClient::contactsReceived);
        alice.client->connectToServer("127.0.0.1", port());
        QVERIFY(connected.wait(TimeoutMs));
        alice.window->setCurrentUser("alice");
        alice.window->show();
        alice.client->login("alice", "motdepasse");
        QVERIFY(contacts.wait(TimeoutMs));

        alice.contacts()->select("bob");
        auto *chat = alice.window->findChild<ChatView *>();
        QVERIFY(chat->isLoading()); // historique demandé, pas encore reçu
        QTRY_COMPARE_WITH_TIMEOUT(bubbles(alice).size(), 1, TimeoutMs);
        QVERIFY(!chat->isLoading());
        QCOMPARE(bubbles(alice).first()->text(), QStringLiteral("Message à retrouver"));
        QVERIFY(bubbles(alice).first()->isOutgoing());
    }

    // /leave : même effet que le bouton ; hors du salon, avis du serveur.
    void leaveCommand()
    {
        User alice;
        QVERIFY(signIn(alice, port(), "alice"));
        typeAndSend(alice, "/join reseau");
        QTRY_VERIFY_WITH_TIMEOUT(alice.contacts()->contains("#reseau"), TimeoutMs);
        typeAndSend(alice, "/leave RESEAU");
        QTRY_VERIFY_WITH_TIMEOUT(!alice.contacts()->contains("#reseau"), TimeoutMs);
        typeAndSend(alice, "/leave reseau");
        auto *notice = alice.child<QLabel>("chatNotice");
        QTRY_COMPARE_WITH_TIMEOUT(notice->text(), errorMessage(ErrorCode::NotInRoom), TimeoutMs);
    }

    // Le profil affiche le pseudo tel qu'enregistré, pas tel que tapé.
    void profileShowsStoredPseudo()
    {
        User alice;
        QVERIFY(signIn(alice, port(), "Alice", false)); // compte « Alice »
        LoginWindow login(alice.client.get());
        QSignalSpy loggedIn(&login, &LoginWindow::loggedIn);
        login.findChild<QSpinBox *>("portSpin")->setValue(port());
        login.findChild<QLineEdit *>("pseudoEdit")->setText("aLiCe");
        login.findChild<QLineEdit *>("passwordEdit")->setText("motdepasse");
        QTest::mouseClick(login.findChild<QPushButton *>("loginButton"), Qt::LeftButton);
        QVERIFY(loggedIn.wait(TimeoutMs));
        alice.window->setCurrentUser(loggedIn.first().at(0).toString());
        QCOMPARE(alice.child<QLabel>("profileName")->text(), QStringLiteral("Alice"));
    }

    void invalidRoomNameShowsNotice()
    {
        User alice;
        QVERIFY(signIn(alice, port(), "alice"));
        typeAndSend(alice, "/join x");
        QCOMPARE(alice.child<QLabel>("chatNotice")->text(), errorMessage(ErrorCode::InvalidRoom));
        QCOMPARE(alice.contacts()->count(), 0);
    }
};

QTEST_MAIN(TestMainWindow)
#include "tst_mainwindow.moc"

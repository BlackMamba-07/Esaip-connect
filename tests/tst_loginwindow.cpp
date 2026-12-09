#include <QtTest>

#include <QLabel>
#include <QLineEdit>
#include <QLoggingCategory>
#include <QPushButton>
#include <QSpinBox>

#include <memory>

#include "ChatServer.h"
#include "Database.h"
#include "LoginWindow.h"
#include "NetworkClient.h"
#include "Protocol.h"
#include "Spinner.h"

using namespace Protocol;

namespace {
constexpr int TimeoutMs = 8000;
}

// Pilote l'écran de connexion comme le ferait un utilisateur (frappe au
// clavier, clics), face à un vrai serveur. Lancé avec QT_QPA_PLATFORM=offscreen :
// les fenêtres existent mais ne s'affichent pas à l'écran.
class TestLoginWindow : public QObject
{
    Q_OBJECT

private:
    std::unique_ptr<Database> m_db;
    std::unique_ptr<ChatServer> m_server;
    std::unique_ptr<NetworkClient> m_client;
    std::unique_ptr<LoginWindow> m_window;

    template<typename T>
    T *child(const char *name) { return m_window->findChild<T *>(name); }

    QString message() { return child<QLabel>("messageLabel")->text(); }

    void fill(const QString &pseudo, const QString &password)
    {
        child<QSpinBox>("portSpin")->setValue(m_server ? m_server->serverPort() : 1);
        child<QLineEdit>("pseudoEdit")->clear();
        QTest::keyClicks(child<QLineEdit>("pseudoEdit"), pseudo);
        child<QLineEdit>("passwordEdit")->clear();
        QTest::keyClicks(child<QLineEdit>("passwordEdit"), password);
    }

    void click(const char *buttonName)
    {
        QTest::mouseClick(child<QPushButton>(buttonName), Qt::LeftButton);
    }

    // Attend que le formulaire soit de nouveau utilisable (réponse reçue).
    bool waitIdle()
    {
        return QTest::qWaitFor([&] { return child<QPushButton>("loginButton")->isEnabled(); },
                               TimeoutMs);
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
        m_client = std::make_unique<NetworkClient>();
        m_window = std::make_unique<LoginWindow>(m_client.get());
        m_window->show();
    }

    void cleanup()
    {
        m_window.reset();
        m_client.reset();
        m_server.reset();
        m_db.reset();
    }

    void defaultValues()
    {
        QCOMPARE(child<QLineEdit>("hostEdit")->text(), QStringLiteral("127.0.0.1"));
        QCOMPARE(m_window->minimumSize(), QSize(800, 550));
        QCOMPARE(child<QLineEdit>("passwordEdit")->echoMode(), QLineEdit::Password);
    }

    // Critère de fin de phase 3 : un client se connecte depuis l'interface.
    void registerThenLoginThroughUi()
    {
        QSignalSpy loggedIn(m_window.get(), &LoginWindow::loggedIn);

        fill("alice", "motdepasse");
        click("registerButton");
        QVERIFY(waitIdle());
        QVERIFY2(message().startsWith("Compte créé"), qPrintable(message()));
        QVERIFY(child<QLineEdit>("passwordEdit")->text().isEmpty());

        QTest::keyClicks(child<QLineEdit>("passwordEdit"), "motdepasse");
        click("loginButton");
        QVERIFY(loggedIn.wait(TimeoutMs));
        QCOMPARE(loggedIn.first().at(0).toString(), QStringLiteral("alice"));
        QVERIFY(m_server->isOnline("alice"));
    }

    // Connexion en tapant « ALICE » pour le compte « Alice » : la fenêtre
    // reçoit le pseudo tel qu'enregistré, renvoyé par le serveur.
    void loginGivesStoredPseudoCase()
    {
        QSignalSpy loggedIn(m_window.get(), &LoginWindow::loggedIn);
        fill("Alice", "motdepasse");
        click("registerButton");
        QVERIFY(waitIdle());
        child<QLineEdit>("pseudoEdit")->setText("ALICE");
        QTest::keyClicks(child<QLineEdit>("passwordEdit"), "motdepasse");
        click("loginButton");
        QVERIFY(loggedIn.wait(TimeoutMs));
        QCOMPARE(loggedIn.first().at(0).toString(), QStringLiteral("Alice"));
    }

    void enterKeyLogsIn()
    {
        QSignalSpy loggedIn(m_window.get(), &LoginWindow::loggedIn);
        fill("alice", "motdepasse");
        click("registerButton");
        QVERIFY(waitIdle());
        QTest::keyClicks(child<QLineEdit>("passwordEdit"), "motdepasse");
        QTest::keyClick(child<QLineEdit>("passwordEdit"), Qt::Key_Return);
        QVERIFY(loggedIn.wait(TimeoutMs));
    }

    void wrongPasswordShowsServerMessage()
    {
        fill("alice", "motdepasse");
        click("registerButton");
        QVERIFY(waitIdle());

        QSignalSpy loggedIn(m_window.get(), &LoginWindow::loggedIn);
        QTest::keyClicks(child<QLineEdit>("passwordEdit"), "mauvais-mdp");
        click("loginButton");
        QVERIFY(waitIdle());
        QCOMPARE(message(), errorMessage(ErrorCode::BadCredentials));
        QCOMPARE(loggedIn.count(), 0);
    }

    void duplicatePseudoShowsServerMessage()
    {
        fill("alice", "motdepasse");
        click("registerButton");
        QVERIFY(waitIdle());
        fill("ALICE", "motdepasse");
        click("registerButton");
        QVERIFY(waitIdle());
        QCOMPARE(message(), errorMessage(ErrorCode::PseudoTaken));
    }

    // Erreurs détectées localement : rien n'est envoyé au serveur.
    void invalidInputRejectedLocally()
    {
        fill("al", "motdepasse");
        click("loginButton");
        QCOMPARE(message(), errorMessage(ErrorCode::InvalidPseudo));

        fill("alice", "court");
        click("registerButton");
        QCOMPARE(message(), errorMessage(ErrorCode::WeakPassword));

        QVERIFY(!m_client->isConnected());
        QVERIFY(child<QPushButton>("loginButton")->isEnabled());
    }

    // Serveur arrêté : message clair et formulaire de nouveau utilisable.
    void serverDownShowsError()
    {
        const quint16 port = m_server->serverPort();
        m_server.reset();
        fill("alice", "motdepasse");
        child<QSpinBox>("portSpin")->setValue(port);
        click("loginButton");
        QVERIFY(!child<QPushButton>("loginButton")->isEnabled()); // occupé pendant l'essai
        // Chargement visible : le bouton tourne et dit ce qu'il fait.
        QVERIFY(child<Spinner>("loginSpinner")->isVisible());
        QVERIFY(!child<Spinner>("registerSpinner")->isVisible());
        QCOMPARE(child<QPushButton>("loginButton")->text(), QStringLiteral("Connexion…"));
        QVERIFY(waitIdle());
        QVERIFY(!child<Spinner>("loginSpinner")->isVisible());
        QCOMPARE(child<QPushButton>("loginButton")->text(), QStringLiteral("Se connecter"));
        QVERIFY2(message().contains("Serveur injoignable") || message().contains("ne répond pas"),
                 qPrintable(message()));
    }
};

QTEST_MAIN(TestLoginWindow)
#include "tst_loginwindow.moc"

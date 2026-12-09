#include "LoginWindow.h"

#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QStyle>
#include <QVBoxLayout>

#include "Animations.h"
#include "AppIcon.h"
#include "NetworkClient.h"
#include "Protocol.h"
#include "Spinner.h"
#include "Validation.h"

using namespace Protocol;

namespace {

QLabel *fieldLabel(const QString &text)
{
    auto *label = new QLabel(text);
    label->setObjectName("fieldLabel");
    return label;
}

// Indicateur de chargement posé à gauche dans un bouton, caché par défaut.
Spinner *attachSpinner(QPushButton *button, const char *name)
{
    auto *spinner = new Spinner(16);
    spinner->setObjectName(name);
    spinner->hide();
    auto *layout = new QHBoxLayout(button);
    layout->setContentsMargins(14, 0, 0, 0);
    layout->addWidget(spinner);
    layout->addStretch();
    return spinner;
}

} // namespace

LoginWindow::LoginWindow(NetworkClient *client, QWidget *parent)
    : QWidget(parent)
    , m_client(client)
    , m_hostEdit(new QLineEdit(QStringLiteral("127.0.0.1")))
    , m_portSpin(new QSpinBox)
    , m_pseudoEdit(new QLineEdit)
    , m_passwordEdit(new QLineEdit)
    , m_loginButton(new QPushButton(QStringLiteral("Se connecter")))
    , m_registerButton(new QPushButton(QStringLiteral("Créer un compte")))
    , m_messageLabel(new QLabel)
{
    setWindowTitle(applicationName());
    setMinimumSize(800, 550);

    // Les noms d'objets servent au style (style.qss) et aux tests automatiques.
    m_hostEdit->setObjectName("hostEdit");
    m_portSpin->setObjectName("portSpin");
    m_pseudoEdit->setObjectName("pseudoEdit");
    m_passwordEdit->setObjectName("passwordEdit");
    m_loginButton->setObjectName("loginButton");
    m_registerButton->setObjectName("registerButton");
    m_messageLabel->setObjectName("messageLabel");

    m_portSpin->setRange(1, 65535);
    m_portSpin->setValue(DefaultPort);
    m_portSpin->setButtonSymbols(QAbstractSpinBox::NoButtons); // le port se tape au clavier
    m_pseudoEdit->setMaxLength(Validation::PseudoMaxLength);
    m_pseudoEdit->setPlaceholderText(QStringLiteral("3 à 20 caractères : lettres, chiffres, _ ou -"));
    m_passwordEdit->setEchoMode(QLineEdit::Password);
    m_passwordEdit->setPlaceholderText(QStringLiteral("8 caractères minimum"));
    m_messageLabel->setTextFormat(Qt::PlainText); // un texte venu du réseau n'est jamais du HTML
    m_messageLabel->setWordWrap(true);
    // Place réservée pour deux lignes : un message long ne doit ni écraser
    // les champs (calcul de hauteur imparfait des QLabel à retour à la ligne)
    // ni faire sauter la carte quand il apparaît.
    m_messageLabel->ensurePolished();
    m_messageLabel->setMinimumHeight(2 * m_messageLabel->fontMetrics().lineSpacing() + 4);
    m_messageLabel->setAlignment(Qt::AlignLeft | Qt::AlignTop);

    auto *logo = new QLabel;
    logo->setObjectName("appLogo");
    logo->setPixmap(AppIcon::logo(52));
    auto *title = new QLabel(applicationName());
    title->setObjectName("appTitle");
    title->setAlignment(Qt::AlignCenter);
    auto *subtitle = new QLabel(QStringLiteral("Messagerie instantanée · version %1")
                                    .arg(QStringLiteral(ESAIP_VERSION)));
    subtitle->setObjectName("appSubtitle");
    subtitle->setAlignment(Qt::AlignCenter);

    // Adresse et port sur la même ligne.
    auto *serverRow = new QHBoxLayout;
    auto *hostColumn = new QVBoxLayout;
    hostColumn->addWidget(fieldLabel(QStringLiteral("Adresse du serveur")));
    hostColumn->addWidget(m_hostEdit);
    auto *portColumn = new QVBoxLayout;
    portColumn->addWidget(fieldLabel(QStringLiteral("Port")));
    portColumn->addWidget(m_portSpin);
    serverRow->addLayout(hostColumn, 3);
    serverRow->addLayout(portColumn, 1);

    m_loginSpinner = attachSpinner(m_loginButton, "loginSpinner");
    m_registerSpinner = attachSpinner(m_registerButton, "registerSpinner");

    auto *card = new QFrame;
    m_card = card;
    card->setObjectName("loginCard");
    card->setFixedWidth(400);
    auto *cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(32, 28, 32, 28);
    cardLayout->setSpacing(8);
    // Logo à gauche du nom, comme le logo horizontal de l'application.
    auto *brandRow = new QHBoxLayout;
    brandRow->setSpacing(14);
    brandRow->addStretch();
    brandRow->addWidget(logo);
    brandRow->addWidget(title);
    brandRow->addStretch();
    cardLayout->addLayout(brandRow);
    cardLayout->addWidget(subtitle);
    cardLayout->addSpacing(16);
    cardLayout->addLayout(serverRow);
    cardLayout->addWidget(fieldLabel(QStringLiteral("Pseudo")));
    cardLayout->addWidget(m_pseudoEdit);
    cardLayout->addWidget(fieldLabel(QStringLiteral("Mot de passe")));
    cardLayout->addWidget(m_passwordEdit);
    cardLayout->addSpacing(12);
    cardLayout->addWidget(m_loginButton);
    cardLayout->addWidget(m_registerButton);
    cardLayout->addWidget(m_messageLabel);

    // La carte reste centrée quelle que soit la taille de la fenêtre.
    // Centrage par ressorts plutôt que par Qt::AlignHCenter : avec un
    // alignement, Qt ne recalcule pas la hauteur du message selon la largeur.
    auto *centerRow = new QHBoxLayout;
    centerRow->addStretch();
    centerRow->addWidget(card);
    centerRow->addStretch();
    auto *outer = new QVBoxLayout(this);
    outer->addStretch();
    outer->addLayout(centerRow);
    outer->addStretch();

    connect(m_loginButton, &QPushButton::clicked, this, &LoginWindow::onLoginClicked);
    connect(m_registerButton, &QPushButton::clicked, this, &LoginWindow::onRegisterClicked);
    connect(m_passwordEdit, &QLineEdit::returnPressed, this, &LoginWindow::onLoginClicked);
    connect(m_pseudoEdit, &QLineEdit::returnPressed, this, &LoginWindow::onLoginClicked);

    connect(m_client, &NetworkClient::connected, this, &LoginWindow::onConnected);
    connect(m_client, &NetworkClient::connectionFailed, this, &LoginWindow::onConnectionFailed);
    connect(m_client, &NetworkClient::disconnected, this, &LoginWindow::onDisconnected);
    connect(m_client, &NetworkClient::requestSucceeded, this, &LoginWindow::onRequestSucceeded);
    connect(m_client, &NetworkClient::requestFailed, this, &LoginWindow::onRequestFailed);
}

void LoginWindow::showError(const QString &text)
{
    setMessage(text, "error");
}

void LoginWindow::showInfo(const QString &text)
{
    setMessage(text, "info");
}

void LoginWindow::reset()
{
    m_pending = Action::None;
    m_passwordEdit->clear();
    setBusy(false);
    setMessage(QString(), "info");
}

void LoginWindow::onLoginClicked()
{
    if (m_loginButton->isEnabled())
        start(Action::Login);
}

void LoginWindow::onRegisterClicked()
{
    start(Action::Register);
}

void LoginWindow::start(Action action)
{
    const QString pseudo = m_pseudoEdit->text().trimmed();
    const QString password = m_passwordEdit->text();

    // Contrôle local avant tout envoi : réponse immédiate pour l'utilisateur.
    // Le serveur refait toujours la vérification, c'est lui qui fait foi.
    if (!Validation::isValidPseudo(pseudo)) {
        fail(errorMessage(ErrorCode::InvalidPseudo));
        return;
    }
    if (action == Action::Register && !Validation::isValidPassword(password)) {
        fail(errorMessage(ErrorCode::WeakPassword));
        return;
    }
    if (action == Action::Login && password.isEmpty()) {
        fail(QStringLiteral("Saisissez votre mot de passe."));
        return;
    }
    const QString host = m_hostEdit->text().trimmed();
    if (host.isEmpty()) {
        fail(QStringLiteral("Saisissez l'adresse du serveur."));
        return;
    }

    m_pending = action;
    setBusy(true);
    const auto port = static_cast<quint16>(m_portSpin->value());
    if (m_client->isConnectedTo(host, port)) {
        sendPendingAction(); // connexion déjà ouverte (ex. juste après l'inscription)
    } else {
        showInfo(QStringLiteral("Connexion au serveur…"));
        m_client->connectToServer(host, port);
    }
}

void LoginWindow::sendPendingAction()
{
    const QString pseudo = m_pseudoEdit->text().trimmed();
    if (m_pending == Action::Register)
        m_client->registerAccount(pseudo, m_passwordEdit->text());
    else if (m_pending == Action::Login)
        m_client->login(pseudo, m_passwordEdit->text());
}

void LoginWindow::onConnected()
{
    if (m_pending != Action::None)
        sendPendingAction();
}

void LoginWindow::onConnectionFailed(const QString &reason)
{
    if (m_pending == Action::None)
        return;
    finish();
    fail(reason);
}

void LoginWindow::onDisconnected()
{
    if (m_pending == Action::None)
        return;
    finish();
    fail(QStringLiteral("La connexion au serveur a été interrompue."));
}

void LoginWindow::onRequestSucceeded(const QString &request)
{
    if (request == Type::Register && m_pending == Action::Register) {
        finish();
        m_passwordEdit->clear();
        showInfo(QStringLiteral("Compte créé. Saisissez votre mot de passe pour vous connecter."));
        m_passwordEdit->setFocus();
    } else if (request == Type::Login && m_pending == Action::Login) {
        // Pseudo tel qu'enregistré (« alice » même si on a tapé « ALICE ») ;
        // à défaut (ancien serveur), celui qui a été saisi.
        QString pseudo = m_client->loggedInPseudo();
        if (pseudo.isEmpty())
            pseudo = m_pseudoEdit->text().trimmed();
        finish();
        m_passwordEdit->clear();
        setMessage(QString(), "info");
        emit loggedIn(pseudo);
    }
}

void LoginWindow::onRequestFailed(const QString &request, const QString &code, const QString &message)
{
    Q_UNUSED(code)
    // Cet écran ne traite que les réponses aux demandes qu'il a lui-même envoyées.
    const bool mine = (request == Type::Register && m_pending == Action::Register)
                      || (request == Type::Login && m_pending == Action::Login);
    if (!mine)
        return;
    finish();
    fail(message);
}

void LoginWindow::finish()
{
    m_pending = Action::None;
    setBusy(false);
}

void LoginWindow::fail(const QString &text)
{
    showError(text);
    Animations::shake(m_card);
}

void LoginWindow::setBusy(bool busy)
{
    m_loginButton->setEnabled(!busy);
    m_registerButton->setEnabled(!busy);
    m_hostEdit->setEnabled(!busy);
    m_portSpin->setEnabled(!busy);
    m_pseudoEdit->setEnabled(!busy);
    m_passwordEdit->setEnabled(!busy);

    // Le bouton de l'action en cours tourne et dit ce qu'il fait.
    const bool loggingIn = busy && m_pending == Action::Login;
    const bool registering = busy && m_pending == Action::Register;
    m_loginButton->setText(loggingIn ? QStringLiteral("Connexion…") : QStringLiteral("Se connecter"));
    m_registerButton->setText(registering ? QStringLiteral("Création du compte…")
                                          : QStringLiteral("Créer un compte"));
    m_loginSpinner->setVisible(loggingIn);
    m_registerSpinner->setVisible(registering);
}

void LoginWindow::setMessage(const QString &text, const char *kind)
{
    // Un nouveau message apparaît en fondu (même texte : rien ne bouge).
    if (!text.isEmpty() && text != m_messageLabel->text())
        Animations::fadeIn(m_messageLabel, Animations::FastMs);
    m_messageLabel->setText(text);
    // La couleur dépend de la propriété "kind" (voir style.qss) ; Qt ne
    // réapplique le style après un changement de propriété que si on le lui demande.
    m_messageLabel->setProperty("kind", kind);
    m_messageLabel->style()->unpolish(m_messageLabel);
    m_messageLabel->style()->polish(m_messageLabel);
}

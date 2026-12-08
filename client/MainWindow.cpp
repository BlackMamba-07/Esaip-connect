#include "MainWindow.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QSplitter>
#include <QStyle>
#include <QTimer>
#include <QVBoxLayout>

#include "Avatar.h"
#include "ChatView.h"
#include "CommandParser.h"
#include "ContactListWidget.h"
#include "NetworkClient.h"
#include "Validation.h"

using namespace Protocol;

namespace {
// Délai après la dernière frappe avant d'interroger le serveur : on évite
// d'envoyer une requête à chaque lettre tapée.
constexpr int SearchDelayMs = 300;
}

MainWindow::MainWindow(NetworkClient *client, QWidget *parent)
    : QMainWindow(parent)
    , m_client(client)
    , m_searchEdit(new QLineEdit)
    , m_searchTimer(new QTimer(this))
    , m_searchResults(new QListWidget)
    , m_addButton(new QPushButton(QStringLiteral("Ajouter aux contacts")))
    , m_sidebarMessage(new QLabel)
    , m_contacts(new ContactListWidget)
    , m_profileAvatar(new Avatar)
    , m_profileName(new QLabel)
    , m_chatView(new ChatView)
{
    setWindowTitle(applicationName());
    setMinimumSize(800, 550);
    resize(1000, 650);

    auto *splitter = new QSplitter;
    splitter->setChildrenCollapsible(false);
    splitter->addWidget(createSidebar());
    splitter->addWidget(m_chatView);
    splitter->setStretchFactor(1, 1); // la discussion prend la place libre
    splitter->setSizes({300, 700});
    setCentralWidget(splitter);

    m_searchTimer->setSingleShot(true);
    m_searchTimer->setInterval(SearchDelayMs);
    connect(m_searchEdit, &QLineEdit::textEdited, m_searchTimer, qOverload<>(&QTimer::start));
    connect(m_searchTimer, &QTimer::timeout, this, &MainWindow::runSearch);
    connect(m_searchResults, &QListWidget::currentItemChanged, this,
            [this](QListWidgetItem *item) { m_addButton->setEnabled(item != nullptr); });
    connect(m_searchResults, &QListWidget::itemDoubleClicked, this, &MainWindow::onAddContactClicked);
    connect(m_addButton, &QPushButton::clicked, this, &MainWindow::onAddContactClicked);
    connect(m_contacts, &ContactListWidget::contactSelected, this, &MainWindow::onContactSelected);
    connect(m_chatView, &ChatView::inputSubmitted, this, &MainWindow::onInputSubmitted);
    connect(&m_store, &ConversationStore::messageAdded, this, &MainWindow::onMessageAdded);
    connect(&m_store, &ConversationStore::unreadChanged, this, &MainWindow::onUnreadChanged);

    connect(m_client, &NetworkClient::privateMessageReceived, &m_store,
            &ConversationStore::addPrivateMessage);
    connect(m_client, &NetworkClient::searchResultReceived, this, &MainWindow::onSearchResult);
    connect(m_client, &NetworkClient::contactsReceived, this, &MainWindow::onContactsReceived);
    connect(m_client, &NetworkClient::statusChanged, this, &MainWindow::onStatusChanged);
    connect(m_client, &NetworkClient::requestSucceeded, this, &MainWindow::onRequestSucceeded);
    connect(m_client, &NetworkClient::requestFailed, this, &MainWindow::onRequestFailed);
}

QWidget *MainWindow::createSidebar()
{
    auto *sidebar = new QWidget;
    sidebar->setObjectName("sidebar");
    sidebar->setMinimumWidth(260);

    m_searchEdit->setObjectName("searchEdit");
    m_searchEdit->setPlaceholderText(QStringLiteral("Rechercher un utilisateur…"));
    m_searchEdit->setClearButtonEnabled(true);
    m_searchResults->setObjectName("searchResults");
    m_searchResults->setMaximumHeight(160);
    m_addButton->setObjectName("addContactButton");
    m_sidebarMessage->setObjectName("sidebarMessage");
    m_sidebarMessage->setTextFormat(Qt::PlainText);
    m_sidebarMessage->setWordWrap(true);
    hideSearchResults();
    m_sidebarMessage->hide();

    auto *contactsTitle = new QLabel(QStringLiteral("CONTACTS"));
    contactsTitle->setObjectName("sectionTitle");

    // Profil en bas : avatar, pseudo et déconnexion.
    auto *profile = new QWidget;
    profile->setObjectName("profileBar");
    m_profileName->setObjectName("profileName");
    m_profileName->setTextFormat(Qt::PlainText);
    auto *logoutButton = new QPushButton(QStringLiteral("Déconnexion"));
    logoutButton->setObjectName("logoutButton");
    connect(logoutButton, &QPushButton::clicked, this, &MainWindow::logoutRequested);
    auto *profileLayout = new QHBoxLayout(profile);
    profileLayout->setContentsMargins(12, 10, 12, 10);
    profileLayout->addWidget(m_profileAvatar);
    profileLayout->addWidget(m_profileName, 1);
    profileLayout->addWidget(logoutButton);

    auto *top = new QVBoxLayout;
    top->setContentsMargins(12, 12, 12, 0);
    top->setSpacing(6);
    top->addWidget(m_searchEdit);
    top->addWidget(m_searchResults);
    top->addWidget(m_addButton);
    top->addWidget(m_sidebarMessage);
    top->addSpacing(6);
    top->addWidget(contactsTitle);

    auto *layout = new QVBoxLayout(sidebar);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addLayout(top);
    layout->addWidget(m_contacts, 1);
    layout->addWidget(profile);
    return sidebar;
}

void MainWindow::setCurrentUser(const QString &pseudo)
{
    m_pseudo = pseudo;
    m_pendingContact.clear();
    m_pendingOpen.clear();
    m_store.reset(pseudo);
    m_profileAvatar->setPseudo(pseudo);
    m_profileName->setText(pseudo);
    setWindowTitle(QStringLiteral("%1 - %2").arg(applicationName(), pseudo));

    m_searchEdit->clear();
    hideSearchResults();
    m_sidebarMessage->hide();
    m_contacts->clear();
    m_chatView->clear();
}

void MainWindow::runSearch()
{
    const QString text = m_searchEdit->text().trimmed();
    m_sidebarMessage->hide();
    if (text.isEmpty()) {
        hideSearchResults();
        return;
    }
    m_client->search(text);
}

void MainWindow::onSearchResult(const QStringList &users)
{
    m_searchResults->clear();
    if (users.isEmpty()) {
        hideSearchResults();
        showSidebarMessage(QStringLiteral("Aucun utilisateur trouvé."), "info");
        return;
    }
    // Le texte vient du serveur : les éléments de QListWidget ne sont
    // jamais interprétés comme du HTML.
    m_searchResults->addItems(users);
    m_searchResults->show();
    m_addButton->show();
    m_addButton->setEnabled(false);
}

void MainWindow::onAddContactClicked()
{
    const QListWidgetItem *item = m_searchResults->currentItem();
    if (!item)
        return;
    m_pendingContact = item->text();
    m_client->addContact(m_pendingContact);
}

void MainWindow::onContactsReceived(const QList<ContactInfo> &contacts)
{
    m_contacts->setContacts(contacts);
    // La conversation affichée peut avoir changé de statut entre-temps.
    const QString shown = m_chatView->currentName();
    if (!shown.isEmpty())
        m_chatView->setStatusText(m_contacts->statusText(shown));
}

void MainWindow::onStatusChanged(const QString &pseudo, bool online)
{
    m_contacts->setOnline(pseudo, online);
    if (m_chatView->currentName().compare(pseudo, Qt::CaseInsensitive) == 0)
        m_chatView->setStatusText(m_contacts->statusText(pseudo));
}

void MainWindow::onContactSelected(const QString &pseudo)
{
    const QString key = ConversationStore::keyFor(pseudo);
    m_store.setActive(key); // remet les non-lus à zéro
    m_chatView->showConversation(pseudo, m_contacts->statusText(pseudo), m_store.messages(key));
}

void MainWindow::onInputSubmitted(const QString &input)
{
    const Command command = CommandParser::parse(input);
    switch (command.type) {
    case Command::Type::Empty:
        break;
    case Command::Type::Text:
        if (m_chatView->currentName().isEmpty())
            m_chatView->showNotice(QStringLiteral("Sélectionnez d'abord un contact, ou tapez /msg pseudo texte."), true);
        else
            sendPrivateMessage(m_chatView->currentName(), command.text);
        break;
    case Command::Type::PrivateMessage:
        m_pendingOpen = command.target;
        sendPrivateMessage(command.target, command.text);
        break;
    case Command::Type::Join:
        m_chatView->showNotice(QStringLiteral("Les salons arrivent à la phase 6."), false);
        break;
    case Command::Type::Quit:
        emit logoutRequested();
        break;
    case Command::Type::Help:
        if (command.target.isEmpty())
            m_chatView->showNotice(CommandParser::helpText(), false);
        else
            m_chatView->showNotice(QStringLiteral("Commande inconnue : %1\n%2")
                                       .arg(command.target, CommandParser::helpText()), true);
        break;
    case Command::Type::Invalid:
        m_chatView->showNotice(command.text, true);
        break;
    }
}

void MainWindow::sendPrivateMessage(const QString &to, const QString &text)
{
    // Contrôle local pour une réponse immédiate ; le serveur revérifie.
    if (!Validation::isValidMessage(text)) {
        m_chatView->showNotice(errorMessage(ErrorCode::InvalidMessage), true);
        return;
    }
    // Pas de bulle tout de suite : elle s'affichera à la réception de l'écho
    // envoyé par le serveur, preuve que le message est bien parti.
    m_client->sendPrivateMessage(to, text);
}

void MainWindow::onMessageAdded(const QString &conversation, const QString &name, const ChatMessage &message)
{
    // Message d'une personne hors contacts : on lui crée une ligne.
    if (!m_contacts->contains(name))
        m_contacts->addConversation(name);
    m_contacts->setLastMessage(name, message.outgoing ? QStringLiteral("Vous : ") + message.text
                                                      : message.text);

    if (conversation == m_store.active()) {
        m_chatView->appendMessage(message);
    } else if (message.outgoing && name.compare(m_pendingOpen, Qt::CaseInsensitive) == 0) {
        // Écho d'un /msg : on ouvre la conversation correspondante.
        m_pendingOpen.clear();
        m_contacts->select(name);
    }
}

void MainWindow::onUnreadChanged(const QString &conversation, int count)
{
    m_contacts->setUnread(conversation, count);
}

void MainWindow::onRequestSucceeded(const QString &request)
{
    if (request != Type::AddContact)
        return;
    showSidebarMessage(QStringLiteral("%1 a été ajouté à vos contacts.").arg(m_pendingContact), "info");
    m_pendingContact.clear();
    m_searchEdit->clear();
    hideSearchResults();
}

void MainWindow::onRequestFailed(const QString &request, const QString &code, const QString &message)
{
    Q_UNUSED(code)
    if (request == Type::AddContact || request == Type::Search) {
        showSidebarMessage(message, "error");
    } else if (request == Type::PrivateMsg) {
        m_pendingOpen.clear();
        m_chatView->showNotice(message, true); // ex. « Cet utilisateur est hors ligne »
    }
}

void MainWindow::showSidebarMessage(const QString &text, const char *kind)
{
    m_sidebarMessage->setText(text);
    m_sidebarMessage->setProperty("kind", kind);
    m_sidebarMessage->style()->unpolish(m_sidebarMessage);
    m_sidebarMessage->style()->polish(m_sidebarMessage);
    m_sidebarMessage->show();
}

void MainWindow::hideSearchResults()
{
    m_searchResults->clear();
    m_searchResults->hide();
    m_addButton->hide();
}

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
#include "ContactListWidget.h"
#include "NetworkClient.h"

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
    m_profileAvatar->setPseudo(pseudo);
    m_profileName->setText(pseudo);
    setWindowTitle(QStringLiteral("%1 - %2").arg(applicationName(), pseudo));

    m_searchEdit->clear();
    hideSearchResults();
    m_sidebarMessage->hide();
    m_contacts->setContacts({});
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
    // Le contact affiché à droite peut avoir changé de statut entre-temps.
    const QString shown = m_chatView->currentPseudo();
    if (!shown.isEmpty())
        m_chatView->setOnline(m_contacts->isOnline(shown));
}

void MainWindow::onStatusChanged(const QString &pseudo, bool online)
{
    m_contacts->setOnline(pseudo, online);
    if (m_chatView->currentPseudo().compare(pseudo, Qt::CaseInsensitive) == 0)
        m_chatView->setOnline(online);
}

void MainWindow::onContactSelected(const QString &pseudo)
{
    m_chatView->showContact(pseudo, m_contacts->isOnline(pseudo));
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
    if (request == Type::AddContact || request == Type::Search)
        showSidebarMessage(message, "error");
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

#pragma once

#include <QMainWindow>

#include "Protocol.h"

class Avatar;
class ChatView;
class ContactListWidget;
class NetworkClient;
class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;
class QTimer;

// Fenêtre principale : à gauche la recherche, les contacts et le profil,
// à droite la discussion. Interface uniquement : les données viennent des
// signaux de NetworkClient et les actions repartent par ses méthodes.
class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(NetworkClient *client, QWidget *parent = nullptr);

    // Prépare la fenêtre pour une nouvelle session (vide les listes).
    void setCurrentUser(const QString &pseudo);

signals:
    void logoutRequested();

private slots:
    void runSearch();
    void onSearchResult(const QStringList &users);
    void onAddContactClicked();
    void onContactsReceived(const QList<Protocol::ContactInfo> &contacts);
    void onStatusChanged(const QString &pseudo, bool online);
    void onContactSelected(const QString &pseudo);
    void onRequestSucceeded(const QString &request);
    void onRequestFailed(const QString &request, const QString &code, const QString &message);

private:
    QWidget *createSidebar();
    void showSidebarMessage(const QString &text, const char *kind);
    void hideSearchResults();

    NetworkClient *m_client;
    QString m_pseudo;
    QString m_pendingContact;

    QLineEdit *m_searchEdit;
    QTimer *m_searchTimer;
    QListWidget *m_searchResults;
    QPushButton *m_addButton;
    QLabel *m_sidebarMessage;
    ContactListWidget *m_contacts;
    Avatar *m_profileAvatar;
    QLabel *m_profileName;
    ChatView *m_chatView;
};

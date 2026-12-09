#pragma once

#include <QHash>
#include <QMainWindow>
#include <QSet>
#include <QStringList>

#include "ConversationStore.h"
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

// Fenêtre principale : à gauche la recherche, les conversations et le profil,
// à droite la discussion. Interface uniquement : les données viennent des
// signaux de NetworkClient, la mémoire des messages de ConversationStore,
// l'analyse des commandes de CommandParser.
class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(NetworkClient *client, QWidget *parent = nullptr);

    // Prépare la fenêtre pour une nouvelle session (vide tout).
    void setCurrentUser(const QString &pseudo);

    // Demande à rejoindre un salon (bouton « Rejoindre un salon » ou /join).
    void requestJoin(const QString &room);

signals:
    void logoutRequested();

private slots:
    void runSearch();
    void onSearchResult(const QStringList &users);
    void onAddContactClicked();
    void onContactsReceived(const QList<Protocol::ContactInfo> &contacts);
    void onStatusChanged(const QString &pseudo, bool online);
    void onContactSelected(const QString &pseudo);
    void onInputSubmitted(const QString &input);
    void onMessageAdded(const QString &conversation, const QString &name, const ChatMessage &message);
    void onUnreadChanged(const QString &conversation, int count);
    void onHistoryLoaded(const QString &conversation, const QString &name);
    void onRequestSucceeded(const QString &request);
    void onRequestFailed(const QString &request, const QString &code, const QString &message);
    void onJoinRoomClicked();
    void onRoomJoined(const QString &room, const QString &pseudo, const QStringList &members);
    void onRoomLeft(const QString &room, const QString &pseudo);
    void onLeaveRoomRequested();

private:
    QWidget *createSidebar();
    void showSidebarMessage(const QString &text, const char *kind);
    void hideSearchResults();
    void sendPrivateMessage(const QString &to, const QString &text);
    void sendRoomMessage(const QString &room, const QString &text);
    // Texte sous le nom dans l'en-tête : statut d'un contact ou membres d'un salon.
    QString headerStatus(const QString &name) const;
    void refreshRoom(const QString &room);
    bool isMe(const QString &pseudo) const;
    // Aperçu affiché sous le nom : « Vous : … », « bob : … » (salon) ou le texte.
    static QString preview(const QString &name, const ChatMessage &message);

    NetworkClient *m_client;
    ConversationStore m_store;
    QString m_pseudo;
    QString m_pendingContact;
    QString m_pendingOpen; // conversation à ouvrir à l'arrivée de l'écho d'un /msg
    QHash<QString, QStringList> m_roomMembers; // salons rejoints -> membres
    QSet<QString> m_historyPending; // conversations dont l'historique est attendu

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

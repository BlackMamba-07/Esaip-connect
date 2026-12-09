#pragma once

#include <QDate>
#include <QWidget>

#include "ConversationStore.h"

class Avatar;
class QLabel;
class QLineEdit;
class QPushButton;
class QScrollArea;
class QVBoxLayout;

// Partie droite de la fenêtre : en-tête (nom, statut), messages défilants
// avec séparateurs de date, zone d'avis, champ de saisie et bouton d'envoi.
class ChatView : public QWidget
{
    Q_OBJECT

public:
    explicit ChatView(QWidget *parent = nullptr);

    // Ouvre une conversation et affiche son historique de la session.
    void showConversation(const QString &name, const QString &status,
                          const QList<ChatMessage> &messages);
    void appendMessage(const ChatMessage &message);
    // Réaffiche tous les messages de la conversation ouverte (historique reçu),
    // sans toucher à l'en-tête, à l'avis ni à la saisie.
    void replaceMessages(const QList<ChatMessage> &messages);
    void setStatusText(const QString &status);
    void clear();
    // Place le curseur dans le champ de saisie (prêt pour /join, /msg...).
    void focusInput();
    QString currentName() const;
    // Vrai si la conversation affichée est un salon ("#reseau").
    bool isRoom() const;

    // Message d'information ou d'erreur au-dessus du champ de saisie.
    void showNotice(const QString &text, bool error);
    void hideNotice();

signals:
    // L'utilisateur a validé sa saisie (Entrée ou bouton Envoyer).
    void inputSubmitted(const QString &text);
    // Bouton « Quitter le salon » de l'en-tête.
    void leaveRoomRequested();

private:
    void clearMessages();
    void addDateSeparatorIfNeeded(const QDateTime &time);
    void submit();

    QString m_name;
    QDate m_lastDate;

    QWidget *m_header;
    Avatar *m_avatar;
    QLabel *m_title;
    QLabel *m_status;
    QPushButton *m_leaveButton;
    QScrollArea *m_scrollArea;
    QVBoxLayout *m_messagesLayout;
    QLabel *m_placeholder;
    QLabel *m_notice;
    QLineEdit *m_input;
    QPushButton *m_sendButton;
};

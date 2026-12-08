#pragma once

#include <QListWidget>

#include "Protocol.h"

// Liste des conversations : avatar à initiale, pseudo, pastille de statut,
// dernier message et nombre de non-lus. Elle contient les contacts, les
// personnes hors contacts avec qui on a échangé un message pendant la session,
// et les salons rejoints (nom commençant par '#', interdit dans un pseudo).
// Interface uniquement : elle affiche ce qu'on lui donne.
class ContactListWidget : public QListWidget
{
    Q_OBJECT

public:
    explicit ContactListWidget(QWidget *parent = nullptr);

    // Remplace les contacts (réponse {"type":"contacts"}). Les conversations
    // hors contacts, derniers messages et non-lus sont conservés.
    void setContacts(const QList<Protocol::ContactInfo> &contacts);

    // Ajoute une ligne pour une personne qui n'est pas dans les contacts.
    void addConversation(const QString &pseudo);

    // Salons : name est de la forme "#reseau".
    void addRoom(const QString &name);
    void setMemberCount(const QString &name, int count);
    void removeEntry(const QString &name);

    void setOnline(const QString &pseudo, bool online);
    void setLastMessage(const QString &pseudo, const QString &text);
    void setUnread(const QString &pseudo, int count);

    bool contains(const QString &pseudo) const;
    bool isOnline(const QString &pseudo) const;
    int unread(const QString &pseudo) const;
    QString statusText(const QString &pseudo) const;
    QString currentPseudo() const;
    void select(const QString &pseudo);

signals:
    void contactSelected(const QString &pseudo);

private:
    QListWidgetItem *findItem(const QString &pseudo) const;
    QListWidgetItem *createItem(const QString &pseudo, bool isContact, bool online,
                                bool isRoom = false);
    void refreshRow(QListWidgetItem *item);
};

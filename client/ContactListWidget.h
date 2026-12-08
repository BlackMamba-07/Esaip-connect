#pragma once

#include <QListWidget>

#include "Protocol.h"

// Liste des contacts : avatar à initiale, pseudo, pastille et texte de statut.
// Interface uniquement : elle affiche ce que le serveur annonce.
class ContactListWidget : public QListWidget
{
    Q_OBJECT

public:
    explicit ContactListWidget(QWidget *parent = nullptr);

    // Remplace toute la liste (réponse {"type":"contacts"}).
    void setContacts(const QList<Protocol::ContactInfo> &contacts);

    // Met à jour un seul contact (événement {"type":"status"}).
    void setOnline(const QString &pseudo, bool online);

    bool contains(const QString &pseudo) const;
    bool isOnline(const QString &pseudo) const;
    QString currentPseudo() const;

signals:
    void contactSelected(const QString &pseudo);

private:
    QListWidgetItem *findItem(const QString &pseudo) const;
    void updateRow(QListWidgetItem *item, bool online);
};

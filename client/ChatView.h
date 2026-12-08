#pragma once

#include <QWidget>

class Avatar;
class QLabel;

// Partie droite de la fenêtre : en-tête de la discussion (nom, statut).
// Phase 4 : en-tête seulement. Bulles, saisie et envoi : phase 5.
class ChatView : public QWidget
{
    Q_OBJECT

public:
    explicit ChatView(QWidget *parent = nullptr);

    void showContact(const QString &pseudo, bool online);
    void setOnline(bool online);
    void clear();
    QString currentPseudo() const;

private:
    QString m_pseudo;
    QWidget *m_header;
    Avatar *m_avatar;
    QLabel *m_title;
    QLabel *m_status;
    QLabel *m_placeholder;
};

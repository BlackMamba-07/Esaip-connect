#pragma once

#include <QWidget>

#include "ConversationStore.h"

// Une bulle de message : envoyée à droite (bleu), reçue à gauche (gris foncé),
// avec l'heure locale. Le texte est toujours affiché en texte brut.
class MessageBubble : public QWidget
{
    Q_OBJECT

public:
    // showSender : afficher le nom de l'expéditeur (utile dans les salons).
    explicit MessageBubble(const ChatMessage &message, bool showSender = false,
                           QWidget *parent = nullptr);

    QString text() const;
    bool isOutgoing() const;

private:
    QString m_text;
    bool m_outgoing;
};

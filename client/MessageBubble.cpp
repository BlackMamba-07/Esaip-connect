#include "MessageBubble.h"

#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QVBoxLayout>

namespace {
constexpr int MaxTextWidth = 480; // largeur maximale du texte d'une bulle, en pixels
}

MessageBubble::MessageBubble(const ChatMessage &message, bool showSender, QWidget *parent)
    : QWidget(parent)
    , m_text(message.text)
    , m_outgoing(message.outgoing)
{
    setObjectName("messageRow");

    auto *bubble = new QFrame(this);
    bubble->setObjectName("bubble");
    bubble->setProperty("outgoing", message.outgoing); // couleur choisie dans style.qss

    auto *layout = new QVBoxLayout(bubble);
    layout->setContentsMargins(12, 8, 12, 6);
    layout->setSpacing(2);

    if (showSender && !message.outgoing) {
        auto *sender = new QLabel(message.from);
        sender->setObjectName("bubbleSender");
        sender->setTextFormat(Qt::PlainText);
        layout->addWidget(sender);
    }

    auto *text = new QLabel(message.text);
    text->setObjectName("bubbleText");
    text->setTextFormat(Qt::PlainText); // jamais interprété comme du HTML
    text->setTextInteractionFlags(Qt::TextSelectableByMouse);
    layout->addWidget(text);

    // Un QLabel avec retour à la ligne choisit souvent une largeur trop
    // étroite. On mesure donc le texte (avec la police du style) : s'il tient
    // sur une ligne, pas de retour à la ligne ; sinon largeur maximale.
    text->ensurePolished();
    int longestLine = 0;
    for (const QString &line : message.text.split('\n'))
        longestLine = qMax(longestLine, text->fontMetrics().horizontalAdvance(line));
    if (longestLine > MaxTextWidth) {
        text->setWordWrap(true);
        text->setFixedWidth(MaxTextWidth);
    }

    // Le serveur envoie l'heure en UTC ; on affiche l'heure locale.
    auto *time = new QLabel(message.time.toLocalTime().toString("HH:mm"));
    time->setObjectName("bubbleTime");
    time->setAlignment(Qt::AlignRight);
    layout->addWidget(time);

    // Envoyée : poussée à droite. Reçue : poussée à gauche.
    auto *row = new QHBoxLayout(this);
    row->setContentsMargins(12, 2, 12, 2);
    if (message.outgoing)
        row->addStretch();
    row->addWidget(bubble);
    if (!message.outgoing)
        row->addStretch();
}

QString MessageBubble::text() const
{
    return m_text;
}

bool MessageBubble::isOutgoing() const
{
    return m_outgoing;
}

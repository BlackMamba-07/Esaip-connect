#include "ChatView.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QStyle>
#include <QVBoxLayout>

#include "Avatar.h"
#include "MessageBubble.h"
#include "Validation.h"

namespace {

QString dateLabel(const QDate &date)
{
    const QDate today = QDate::currentDate();
    if (date == today)
        return QStringLiteral("Aujourd'hui");
    if (date == today.addDays(-1))
        return QStringLiteral("Hier");
    return QLocale(QLocale::French).toString(date, "d MMMM yyyy");
}

} // namespace

ChatView::ChatView(QWidget *parent)
    : QWidget(parent)
    , m_header(new QWidget)
    , m_avatar(new Avatar)
    , m_title(new QLabel)
    , m_status(new QLabel)
    , m_leaveButton(new QPushButton(QStringLiteral("Quitter le salon")))
    , m_scrollArea(new QScrollArea)
    , m_messagesLayout(nullptr)
    , m_placeholder(new QLabel)
    , m_notice(new QLabel)
    , m_input(new QLineEdit)
    , m_sendButton(new QPushButton(QStringLiteral("Envoyer")))
{
    setObjectName("chatView");
    m_header->setObjectName("chatHeader");
    m_title->setObjectName("chatTitle");
    m_title->setTextFormat(Qt::PlainText);
    m_status->setObjectName("chatStatus");
    m_status->setTextFormat(Qt::PlainText); // liste des membres : pseudos des utilisateurs
    m_leaveButton->setObjectName("leaveRoomButton");
    connect(m_leaveButton, &QPushButton::clicked, this, &ChatView::leaveRoomRequested);
    m_placeholder->setObjectName("chatPlaceholder");
    m_placeholder->setAlignment(Qt::AlignCenter);
    m_notice->setObjectName("chatNotice");
    m_notice->setTextFormat(Qt::PlainText);
    m_notice->setWordWrap(true);
    m_input->setObjectName("messageEdit");
    m_input->setPlaceholderText(QStringLiteral("Écrire un message, ou /help pour les commandes"));
    m_input->setMaxLength(Validation::MessageMaxLength + 50); // place pour "/msg pseudo "
    m_sendButton->setObjectName("sendButton");

    // En-tête : avatar, nom, statut (ou membres d'un salon), bouton pour quitter un salon.
    auto *titles = new QVBoxLayout;
    titles->setSpacing(0);
    titles->addWidget(m_title);
    titles->addWidget(m_status);
    auto *headerLayout = new QHBoxLayout(m_header);
    headerLayout->setContentsMargins(16, 10, 16, 10);
    headerLayout->addWidget(m_avatar);
    headerLayout->addLayout(titles, 1);
    headerLayout->addWidget(m_leaveButton);

    // Messages : un ressort en haut pousse les bulles vers le bas, comme
    // dans une messagerie classique.
    auto *messages = new QWidget;
    messages->setObjectName("messageList");
    m_messagesLayout = new QVBoxLayout(messages);
    m_messagesLayout->setContentsMargins(0, 12, 0, 12);
    m_messagesLayout->setSpacing(4);
    m_messagesLayout->addStretch();
    m_scrollArea->setObjectName("messageArea");
    m_scrollArea->setWidget(messages);
    m_scrollArea->setWidgetResizable(true);
    m_scrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

    // Défilement automatique en bas dès que le contenu grandit.
    QScrollBar *bar = m_scrollArea->verticalScrollBar();
    connect(bar, &QScrollBar::rangeChanged, bar, [bar](int, int max) { bar->setValue(max); });

    // Saisie.
    auto *inputBar = new QWidget;
    inputBar->setObjectName("inputBar");
    auto *inputLayout = new QHBoxLayout(inputBar);
    inputLayout->setContentsMargins(12, 10, 12, 12);
    inputLayout->addWidget(m_input, 1);
    inputLayout->addWidget(m_sendButton);
    connect(m_input, &QLineEdit::returnPressed, this, &ChatView::submit);
    connect(m_sendButton, &QPushButton::clicked, this, &ChatView::submit);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addWidget(m_header);
    layout->addWidget(m_placeholder, 1);
    layout->addWidget(m_scrollArea, 1);
    layout->addWidget(m_notice);
    layout->addWidget(inputBar);

    clear();
}

void ChatView::showConversation(const QString &name, const QString &status,
                                const QList<ChatMessage> &messages)
{
    m_name = name;
    m_avatar->setPseudo(name);
    m_title->setText(name);
    setStatusText(status);
    m_leaveButton->setVisible(isRoom());
    m_header->show();
    m_placeholder->hide();
    m_scrollArea->show();
    hideNotice();

    clearMessages();
    for (const ChatMessage &message : messages)
        appendMessage(message);
    m_input->setFocus();
}

void ChatView::appendMessage(const ChatMessage &message)
{
    addDateSeparatorIfNeeded(message.time);
    // Insérée à la fin (le ressort reste en première position). Dans un salon,
    // le nom de l'expéditeur est affiché au-dessus des messages reçus.
    m_messagesLayout->addWidget(new MessageBubble(message, isRoom()));
}

void ChatView::replaceMessages(const QList<ChatMessage> &messages)
{
    clearMessages();
    for (const ChatMessage &message : messages)
        appendMessage(message);
}

void ChatView::setStatusText(const QString &status)
{
    m_status->setText(status);
}

void ChatView::clear()
{
    m_name.clear();
    clearMessages();
    m_header->hide();
    m_scrollArea->hide();
    m_placeholder->setText(QStringLiteral(
        "Sélectionnez un contact ou un salon pour discuter,\n"
        "ou tapez /msg pseudo texte, /join salon."));
    m_placeholder->show();
    hideNotice();
    m_input->clear();
}

void ChatView::focusInput()
{
    m_input->setFocus();
}

QString ChatView::currentName() const
{
    return m_name;
}

bool ChatView::isRoom() const
{
    return m_name.startsWith(QLatin1Char('#'));
}

void ChatView::showNotice(const QString &text, bool error)
{
    m_notice->setText(text);
    m_notice->setProperty("kind", error ? "error" : "info");
    m_notice->style()->unpolish(m_notice);
    m_notice->style()->polish(m_notice);
    m_notice->show();
}

void ChatView::hideNotice()
{
    m_notice->hide();
    m_notice->clear();
}

void ChatView::clearMessages()
{
    m_lastDate = QDate();
    // On garde le ressort (élément 0) et on supprime tout le reste.
    while (m_messagesLayout->count() > 1) {
        QLayoutItem *item = m_messagesLayout->takeAt(1);
        delete item->widget();
        delete item;
    }
}

void ChatView::addDateSeparatorIfNeeded(const QDateTime &time)
{
    const QDate date = time.toLocalTime().date();
    if (date == m_lastDate)
        return;
    m_lastDate = date;
    auto *separator = new QLabel(dateLabel(date));
    separator->setObjectName("dateSeparator");
    separator->setAlignment(Qt::AlignCenter);
    m_messagesLayout->addWidget(separator);
}

void ChatView::submit()
{
    const QString text = m_input->text();
    if (text.trimmed().isEmpty())
        return;
    m_input->clear();
    hideNotice();
    emit inputSubmitted(text);
}

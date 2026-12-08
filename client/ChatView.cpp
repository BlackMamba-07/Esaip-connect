#include "ChatView.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QVBoxLayout>

#include "Avatar.h"

ChatView::ChatView(QWidget *parent)
    : QWidget(parent)
    , m_header(new QWidget)
    , m_avatar(new Avatar)
    , m_title(new QLabel)
    , m_status(new QLabel)
    , m_placeholder(new QLabel(QStringLiteral("Sélectionnez un contact pour afficher la discussion.")))
{
    setObjectName("chatView");
    m_header->setObjectName("chatHeader");
    m_title->setObjectName("chatTitle");
    m_title->setTextFormat(Qt::PlainText);
    m_status->setObjectName("chatStatus");
    m_placeholder->setObjectName("chatPlaceholder");
    m_placeholder->setAlignment(Qt::AlignCenter);

    auto *titles = new QVBoxLayout;
    titles->setSpacing(0);
    titles->addWidget(m_title);
    titles->addWidget(m_status);

    auto *headerLayout = new QHBoxLayout(m_header);
    headerLayout->setContentsMargins(16, 10, 16, 10);
    headerLayout->addWidget(m_avatar);
    headerLayout->addLayout(titles, 1);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addWidget(m_header);
    layout->addWidget(m_placeholder, 1);

    clear();
}

void ChatView::showContact(const QString &pseudo, bool online)
{
    m_pseudo = pseudo;
    m_avatar->setPseudo(pseudo);
    m_title->setText(pseudo);
    setOnline(online);
    m_header->show();
    m_placeholder->setText(QStringLiteral("Les messages arrivent à la phase 5."));
}

void ChatView::setOnline(bool online)
{
    m_status->setText(online ? QStringLiteral("En ligne") : QStringLiteral("Hors ligne"));
}

void ChatView::clear()
{
    m_pseudo.clear();
    m_header->hide();
    m_placeholder->setText(QStringLiteral("Sélectionnez un contact pour afficher la discussion."));
}

QString ChatView::currentPseudo() const
{
    return m_pseudo;
}

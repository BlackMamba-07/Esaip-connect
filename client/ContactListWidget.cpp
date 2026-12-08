#include "ContactListWidget.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QStyle>
#include <QVBoxLayout>

#include "Avatar.h"

namespace {

// Données rangées dans chaque ligne de la liste.
constexpr int PseudoRole = Qt::UserRole;
constexpr int OnlineRole = Qt::UserRole + 1;

// Applique la propriété "online" utilisée par style.qss pour la couleur.
void setOnlineProperty(QWidget *widget, bool online)
{
    widget->setProperty("online", online);
    widget->style()->unpolish(widget);
    widget->style()->polish(widget);
}

QWidget *createRow(const QString &pseudo)
{
    auto *row = new QWidget;
    row->setObjectName("contactRow");

    auto *avatar = new Avatar;
    avatar->setPseudo(pseudo);

    auto *name = new QLabel(pseudo);
    name->setObjectName("contactName");
    name->setTextFormat(Qt::PlainText);

    auto *dot = new QLabel;
    dot->setObjectName("statusDot");
    dot->setFixedSize(10, 10);

    auto *status = new QLabel;
    status->setObjectName("statusText");

    auto *statusLine = new QHBoxLayout;
    statusLine->setSpacing(6);
    statusLine->addWidget(dot);
    statusLine->addWidget(status);
    statusLine->addStretch();

    auto *texts = new QVBoxLayout;
    texts->setSpacing(2);
    texts->addWidget(name);
    texts->addLayout(statusLine);

    auto *layout = new QHBoxLayout(row);
    layout->setContentsMargins(10, 8, 10, 8);
    layout->setSpacing(10);
    layout->addWidget(avatar);
    layout->addLayout(texts, 1);
    return row;
}

} // namespace

ContactListWidget::ContactListWidget(QWidget *parent)
    : QListWidget(parent)
{
    setObjectName("contactList");
    setSelectionMode(QAbstractItemView::SingleSelection);
    connect(this, &QListWidget::currentItemChanged, this, [this](QListWidgetItem *item) {
        if (item)
            emit contactSelected(item->data(PseudoRole).toString());
    });
}

void ContactListWidget::setContacts(const QList<Protocol::ContactInfo> &contacts)
{
    const QString selected = currentPseudo();
    clear();
    for (const Protocol::ContactInfo &contact : contacts) {
        auto *item = new QListWidgetItem(this);
        item->setData(PseudoRole, contact.pseudo);
        QWidget *row = createRow(contact.pseudo);
        item->setSizeHint(row->sizeHint());
        setItemWidget(item, row);
        updateRow(item, contact.online);
    }
    // On garde la sélection en cours si le contact est toujours là.
    if (QListWidgetItem *item = findItem(selected))
        setCurrentItem(item);
}

void ContactListWidget::setOnline(const QString &pseudo, bool online)
{
    if (QListWidgetItem *item = findItem(pseudo))
        updateRow(item, online);
}

bool ContactListWidget::contains(const QString &pseudo) const
{
    return findItem(pseudo) != nullptr;
}

bool ContactListWidget::isOnline(const QString &pseudo) const
{
    const QListWidgetItem *item = findItem(pseudo);
    return item && item->data(OnlineRole).toBool();
}

QString ContactListWidget::currentPseudo() const
{
    const QListWidgetItem *item = currentItem();
    return item ? item->data(PseudoRole).toString() : QString();
}

QListWidgetItem *ContactListWidget::findItem(const QString &pseudo) const
{
    if (pseudo.isEmpty())
        return nullptr;
    for (int i = 0; i < count(); ++i) {
        // Pseudos uniques sans tenir compte de la casse.
        if (item(i)->data(PseudoRole).toString().compare(pseudo, Qt::CaseInsensitive) == 0)
            return item(i);
    }
    return nullptr;
}

void ContactListWidget::updateRow(QListWidgetItem *item, bool online)
{
    item->setData(OnlineRole, online);
    QWidget *row = itemWidget(item);
    auto *dot = row->findChild<QLabel *>("statusDot");
    auto *status = row->findChild<QLabel *>("statusText");
    status->setText(online ? QStringLiteral("En ligne") : QStringLiteral("Hors ligne"));
    setOnlineProperty(dot, online);
}

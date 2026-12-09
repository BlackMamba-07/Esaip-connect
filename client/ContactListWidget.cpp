#include "ContactListWidget.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QStyle>
#include <QVBoxLayout>

#include "Animations.h"
#include "Avatar.h"

namespace {

// Données rangées dans chaque ligne de la liste.
constexpr int PseudoRole = Qt::UserRole;
constexpr int OnlineRole = Qt::UserRole + 1;
constexpr int IsContactRole = Qt::UserRole + 2;
constexpr int LastMessageRole = Qt::UserRole + 3;
constexpr int UnreadRole = Qt::UserRole + 4;
constexpr int IsRoomRole = Qt::UserRole + 5;
constexpr int MemberCountRole = Qt::UserRole + 6;

constexpr int PreviewWidth = 170; // largeur de l'aperçu du dernier message, en pixels

// Applique une propriété utilisée par style.qss et réapplique le style.
void setStyleProperty(QWidget *widget, const char *name, const QVariant &value)
{
    widget->setProperty(name, value);
    widget->style()->unpolish(widget);
    widget->style()->polish(widget);
}

// Ligne sélectionnée (fond bleu) : style.qss éclaircit les textes secondaires.
// Le style d'un enfant dépend d'une propriété du parent : on repolit tout.
void setRowSelected(QWidget *row, bool selected)
{
    if (!row || row->property("selected").toBool() == selected)
        return;
    row->setProperty("selected", selected);
    for (QWidget *w : row->findChildren<QWidget *>()) {
        w->style()->unpolish(w);
        w->style()->polish(w);
    }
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

    auto *badge = new QLabel;
    badge->setObjectName("unreadBadge");
    badge->setAlignment(Qt::AlignCenter);
    badge->hide();

    auto *dot = new QLabel;
    dot->setObjectName("statusDot");
    dot->setFixedSize(10, 10);

    auto *subtitle = new QLabel;
    subtitle->setObjectName("statusText");
    subtitle->setTextFormat(Qt::PlainText);

    auto *nameLine = new QHBoxLayout;
    nameLine->addWidget(name, 1);
    nameLine->addWidget(badge);

    auto *statusLine = new QHBoxLayout;
    statusLine->setSpacing(6);
    statusLine->addWidget(dot);
    statusLine->addWidget(subtitle, 1);

    auto *texts = new QVBoxLayout;
    texts->setSpacing(2);
    texts->addLayout(nameLine);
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
    connect(this, &QListWidget::currentItemChanged, this,
            [this](QListWidgetItem *item, QListWidgetItem *previous) {
        if (previous)
            setRowSelected(itemWidget(previous), false);
        if (item) {
            setRowSelected(itemWidget(item), true);
            emit contactSelected(item->data(PseudoRole).toString());
        }
    });
}

void ContactListWidget::setContacts(const QList<Protocol::ContactInfo> &contacts)
{
    // On mémorise ce qui ne vient pas du serveur avant de reconstruire.
    struct Kept { QString pseudo; QString lastMessage; int unread; bool isRoom; int members; };
    QList<Kept> kept;
    for (int i = 0; i < count(); ++i) {
        const QListWidgetItem *it = item(i);
        kept.append({it->data(PseudoRole).toString(), it->data(LastMessageRole).toString(),
                     it->data(UnreadRole).toInt(), it->data(IsRoomRole).toBool(),
                     it->data(MemberCountRole).toInt()});
    }
    const QString selected = currentPseudo();

    blockSignals(true); // pas de contactSelected pendant la reconstruction
    clear();
    for (const Protocol::ContactInfo &contact : contacts)
        createItem(contact.pseudo, true, contact.online);
    for (const Kept &k : kept) {
        QListWidgetItem *it = findItem(k.pseudo);
        if (!it)
            it = createItem(k.pseudo, false, false, k.isRoom); // salon ou hors contacts
        it->setData(MemberCountRole, k.members);
        it->setData(LastMessageRole, k.lastMessage);
        it->setData(UnreadRole, k.unread);
        refreshRow(it);
    }
    if (QListWidgetItem *it = findItem(selected)) {
        setCurrentItem(it);
        setRowSelected(itemWidget(it), true); // signal bloqué : à faire ici
    }
    blockSignals(false);
}

void ContactListWidget::addConversation(const QString &pseudo)
{
    if (!findItem(pseudo))
        createItem(pseudo, false, false);
}

void ContactListWidget::addRoom(const QString &name)
{
    if (!findItem(name))
        createItem(name, false, false, true);
}

void ContactListWidget::setMemberCount(const QString &name, int count)
{
    if (QListWidgetItem *it = findItem(name)) {
        it->setData(MemberCountRole, count);
        refreshRow(it);
    }
}

void ContactListWidget::removeEntry(const QString &name)
{
    delete findItem(name); // QListWidget retire la ligne et son widget
}

void ContactListWidget::setOnline(const QString &pseudo, bool online)
{
    QListWidgetItem *it = findItem(pseudo);
    if (it && it->data(IsContactRole).toBool()) {
        const bool changed = it->data(OnlineRole).toBool() != online;
        it->setData(OnlineRole, online);
        refreshRow(it);
        // La pastille prend sa nouvelle couleur en fondu.
        if (changed)
            Animations::fadeIn(itemWidget(it)->findChild<QLabel *>("statusDot"), 400);
    }
}

void ContactListWidget::setLastMessage(const QString &pseudo, const QString &text)
{
    if (QListWidgetItem *it = findItem(pseudo)) {
        it->setData(LastMessageRole, text);
        refreshRow(it);
    }
}

void ContactListWidget::setUnread(const QString &pseudo, int count)
{
    if (QListWidgetItem *it = findItem(pseudo)) {
        const bool increased = count > it->data(UnreadRole).toInt();
        it->setData(UnreadRole, count);
        refreshRow(it);
        // Nouveau message non lu : bref halo autour de la pastille.
        if (increased)
            Animations::glow(itemWidget(it)->findChild<QLabel *>("unreadBadge"), QColor(0x81, 0xa4, 0xd0));
    }
}

bool ContactListWidget::contains(const QString &pseudo) const
{
    return findItem(pseudo) != nullptr;
}

bool ContactListWidget::isOnline(const QString &pseudo) const
{
    const QListWidgetItem *it = findItem(pseudo);
    return it && it->data(OnlineRole).toBool();
}

int ContactListWidget::unread(const QString &pseudo) const
{
    const QListWidgetItem *it = findItem(pseudo);
    return it ? it->data(UnreadRole).toInt() : 0;
}

QString ContactListWidget::statusText(const QString &pseudo) const
{
    const QListWidgetItem *it = findItem(pseudo);
    if (it && it->data(IsRoomRole).toBool()) {
        const int members = it->data(MemberCountRole).toInt();
        return members > 1 ? QStringLiteral("%1 membres").arg(members) : QStringLiteral("1 membre");
    }
    if (!it || !it->data(IsContactRole).toBool())
        return QStringLiteral("Hors de vos contacts");
    return it->data(OnlineRole).toBool() ? QStringLiteral("En ligne") : QStringLiteral("Hors ligne");
}

QString ContactListWidget::currentPseudo() const
{
    const QListWidgetItem *it = currentItem();
    return it ? it->data(PseudoRole).toString() : QString();
}

void ContactListWidget::select(const QString &pseudo)
{
    if (QListWidgetItem *it = findItem(pseudo))
        setCurrentItem(it);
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

QListWidgetItem *ContactListWidget::createItem(const QString &pseudo, bool isContact, bool online,
                                               bool isRoom)
{
    auto *it = new QListWidgetItem(this);
    it->setData(PseudoRole, pseudo);
    it->setData(IsRoomRole, isRoom);
    it->setData(MemberCountRole, 1);
    it->setData(IsContactRole, isContact);
    it->setData(OnlineRole, online);
    it->setData(UnreadRole, 0);
    QWidget *row = createRow(pseudo);
    it->setSizeHint(row->sizeHint());
    setItemWidget(it, row);
    refreshRow(it);
    return it;
}

void ContactListWidget::refreshRow(QListWidgetItem *it)
{
    QWidget *row = itemWidget(it);
    auto *dot = row->findChild<QLabel *>("statusDot");
    auto *subtitle = row->findChild<QLabel *>("statusText");
    auto *badge = row->findChild<QLabel *>("unreadBadge");

    const bool isContact = it->data(IsContactRole).toBool();
    dot->setVisible(isContact); // statut inconnu hors contacts, sans objet pour un salon
    setStyleProperty(dot, "online", it->data(OnlineRole).toBool());

    // Sous le nom : le dernier message s'il y en a un, sinon le statut.
    QString preview = it->data(LastMessageRole).toString();
    preview.replace('\n', ' ');
    const QString text = preview.isEmpty() ? statusText(it->data(PseudoRole).toString()) : preview;
    subtitle->setText(subtitle->fontMetrics().elidedText(text, Qt::ElideRight, PreviewWidth));

    const int unread = it->data(UnreadRole).toInt();
    badge->setText(unread > 99 ? QStringLiteral("99+") : QString::number(unread));
    badge->setVisible(unread > 0);
}

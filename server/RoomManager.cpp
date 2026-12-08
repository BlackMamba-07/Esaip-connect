#include "RoomManager.h"

bool RoomManager::join(const QString &room, const QString &pseudo)
{
    QStringList &list = m_rooms[room]; // crée le salon s'il n'existe pas
    if (list.contains(pseudo))
        return false;
    list.append(pseudo);
    return true;
}

bool RoomManager::leave(const QString &room, const QString &pseudo)
{
    auto it = m_rooms.find(room);
    if (it == m_rooms.end() || !it->removeOne(pseudo))
        return false;
    if (it->isEmpty())
        m_rooms.erase(it); // salon vide : supprimé
    return true;
}

QStringList RoomManager::leaveAll(const QString &pseudo)
{
    const QStringList rooms = roomsOf(pseudo);
    for (const QString &room : rooms)
        leave(room, pseudo);
    return rooms;
}

bool RoomManager::isMember(const QString &room, const QString &pseudo) const
{
    return m_rooms.value(room).contains(pseudo);
}

bool RoomManager::exists(const QString &room) const
{
    return m_rooms.contains(room);
}

QStringList RoomManager::members(const QString &room) const
{
    return m_rooms.value(room);
}

QStringList RoomManager::roomsOf(const QString &pseudo) const
{
    QStringList rooms;
    for (auto it = m_rooms.cbegin(); it != m_rooms.cend(); ++it) {
        if (it->contains(pseudo))
            rooms.append(it.key());
    }
    rooms.sort(); // ordre stable, plus simple à tester
    return rooms;
}

int RoomManager::roomCount() const
{
    return m_rooms.size();
}

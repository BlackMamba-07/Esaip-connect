#pragma once

#include <QHash>
#include <QString>
#include <QStringList>

// Salons de discussion, gardés en mémoire uniquement (rien en base).
// Un salon existe tant qu'il a au moins un membre : il est créé par la
// première entrée et supprimé quand le dernier membre le quitte.
// Ne connaît pas le réseau : ChatServer se charge de prévenir les membres.
// Les noms de salon reçus ici sont déjà validés et mis en minuscules ;
// les pseudos sont ceux des sessions (casse d'origine, donc comparables tels quels).
class RoomManager
{
public:
    // Faux si cette personne était déjà dans le salon.
    bool join(const QString &room, const QString &pseudo);

    // Faux si cette personne n'était pas dans le salon.
    bool leave(const QString &room, const QString &pseudo);

    // Retire cette personne de tous ses salons (déconnexion) et
    // renvoie la liste des salons quittés.
    QStringList leaveAll(const QString &pseudo);

    bool isMember(const QString &room, const QString &pseudo) const;
    bool exists(const QString &room) const;
    // Membres dans l'ordre d'arrivée.
    QStringList members(const QString &room) const;
    QStringList roomsOf(const QString &pseudo) const;
    int roomCount() const;

private:
    QHash<QString, QStringList> m_rooms; // nom du salon -> membres
};

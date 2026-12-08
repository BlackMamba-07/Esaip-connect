#pragma once

#include <QString>

// Règles métier de la section 8 du cahier des charges.
// Utilisées par le serveur (qui fait foi) et par le client (pour prévenir
// l'utilisateur avant même d'envoyer la requête).
namespace Validation {

constexpr int PseudoMinLength = 3;
constexpr int PseudoMaxLength = 20;
constexpr int PasswordMinLength = 8;
constexpr int RoomMinLength = 2;
constexpr int RoomMaxLength = 30;
constexpr int MessageMaxLength = 2000;

// 3 à 20 caractères parmi [A-Za-z0-9_-].
bool isValidPseudo(const QString &pseudo);

// Au moins 8 caractères (tous les caractères comptent, espaces compris).
bool isValidPassword(const QString &password);

// 2 à 30 caractères parmi [A-Za-z0-9_-], quelle que soit la casse.
bool isValidRoomName(const QString &room);

// Forme canonique d'un nom de salon : en minuscules ("Reseau" -> "reseau").
QString normalizeRoomName(const QString &room);

// Non vide une fois les espaces retirés, 2 000 caractères maximum.
bool isValidMessage(const QString &text);

} // namespace Validation

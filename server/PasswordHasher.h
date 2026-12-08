#pragma once

#include <QByteArray>
#include <QString>

// Protection des mots de passe : on ne stocke jamais le mot de passe,
// seulement un sel aléatoire et l'empreinte PBKDF2-SHA256 qui en dérive.
class PasswordHasher
{
public:
    static constexpr int SaltSize = 16;
    static constexpr int Iterations = 100000;
    static constexpr int KeySize = 32;

    // Sel aléatoire issu du générateur cryptographique du système.
    static QByteArray makeSalt();

    // Empreinte de 32 octets. 100 000 itérations rendent chaque essai
    // coûteux pour un attaquant qui aurait volé la base.
    static QByteArray derive(const QString &password, const QByteArray &salt);

    // Recalcule l'empreinte et la compare en temps constant.
    static bool verify(const QString &password, const QByteArray &salt, const QByteArray &hash);

    // Comparaison dont la durée ne dépend pas de la position de la première
    // différence : un attaquant ne peut pas deviner l'empreinte octet par octet.
    static bool constantTimeEquals(const QByteArray &a, const QByteArray &b);
};

#include "PasswordHasher.h"

#include <QCryptographicHash>
#include <QPasswordDigestor>
#include <QRandomGenerator>

QByteArray PasswordHasher::makeSalt()
{
    QByteArray salt(SaltSize, '\0');
    QRandomGenerator *generator = QRandomGenerator::system();
    for (char &byte : salt)
        byte = static_cast<char>(generator->bounded(256));
    return salt;
}

QByteArray PasswordHasher::derive(const QString &password, const QByteArray &salt)
{
    return QPasswordDigestor::deriveKeyPbkdf2(QCryptographicHash::Sha256, password.toUtf8(),
                                              salt, Iterations, KeySize);
}

bool PasswordHasher::verify(const QString &password, const QByteArray &salt, const QByteArray &hash)
{
    return constantTimeEquals(derive(password, salt), hash);
}

bool PasswordHasher::constantTimeEquals(const QByteArray &a, const QByteArray &b)
{
    if (a.size() != b.size())
        return false;
    // On parcourt toujours tous les octets et on cumule les différences.
    unsigned char difference = 0;
    for (qsizetype i = 0; i < a.size(); ++i)
        difference |= static_cast<unsigned char>(a[i] ^ b[i]);
    return difference == 0;
}

#include "Validation.h"

namespace Validation {

namespace {

// Seuls les caractères ASCII sont acceptés : pas d'accents, d'espaces ni
// de caractères qui se ressemblent visuellement (risque d'usurpation).
bool isNameChar(QChar c)
{
    const char16_t u = c.unicode();
    return (u >= 'a' && u <= 'z') || (u >= 'A' && u <= 'Z') || (u >= '0' && u <= '9')
           || u == '_' || u == '-';
}

bool isValidName(const QString &name, int minLength, int maxLength)
{
    if (name.size() < minLength || name.size() > maxLength)
        return false;
    for (const QChar c : name) {
        if (!isNameChar(c))
            return false;
    }
    return true;
}

} // namespace

bool isValidPseudo(const QString &pseudo)
{
    return isValidName(pseudo, PseudoMinLength, PseudoMaxLength);
}

bool isValidPassword(const QString &password)
{
    return password.size() >= PasswordMinLength;
}

bool isValidRoomName(const QString &room)
{
    return isValidName(room, RoomMinLength, RoomMaxLength);
}

QString normalizeRoomName(const QString &room)
{
    return room.toLower();
}

bool isValidMessage(const QString &text)
{
    return !text.trimmed().isEmpty() && text.size() <= MessageMaxLength;
}

} // namespace Validation

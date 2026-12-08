#include "Avatar.h"

Avatar::Avatar(QWidget *parent)
    : QLabel(parent)
{
    setObjectName("avatar");
    setFixedSize(36, 36);
    setAlignment(Qt::AlignCenter);
    setTextFormat(Qt::PlainText);
}

void Avatar::setPseudo(const QString &pseudo)
{
    setText(pseudo.isEmpty() ? QString() : pseudo.left(1).toUpper());
}

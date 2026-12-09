#include "AppIcon.h"

#include <QGuiApplication>

namespace AppIcon {

QIcon icon()
{
    QIcon result;
    for (int size : {16, 24, 32, 48, 64, 128, 256})
        result.addFile(QStringLiteral(":/icons/app-%1.png").arg(size), QSize(size, size));
    return result;
}

QPixmap logo(int size)
{
    // Sur un écran à 150 %, un logo de 72 px en occupe 108 réels : on part de
    // la grande image et on la réduit à la taille réelle pour qu'il reste net.
    const qreal ratio = qGuiApp ? qGuiApp->devicePixelRatio() : 1.0;
    QPixmap pixmap(QStringLiteral(":/icons/app-256.png"));
    if (pixmap.isNull())
        return pixmap;
    const int pixels = qRound(size * ratio);
    pixmap = pixmap.scaled(pixels, pixels, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    pixmap.setDevicePixelRatio(ratio);
    return pixmap;
}

} // namespace AppIcon

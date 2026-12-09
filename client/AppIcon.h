#pragma once

#include <QIcon>
#include <QPixmap>

// Icône et logo de l'application, tirés des PNG embarqués (resources.qrc),
// eux-mêmes extraits de resources/logo/esaip-connect.ico.
namespace AppIcon {

// Icône à toutes les tailles (16 à 256 px) : Windows choisit la bonne
// pour la barre de titre, la barre des tâches, Alt+Tab...
QIcon icon();

// Logo carré de « size » pixels logiques, net sur un écran haute densité.
// Vide si les ressources ne sont pas embarquées (cas des tests).
QPixmap logo(int size);

} // namespace AppIcon

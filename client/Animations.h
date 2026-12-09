#pragma once

#include <QColor>
#include <Qt>

class QWidget;

// Petites animations de l'interface (fondus, glissements, secousse, halo).
//
// Règle commune : l'état réel du widget (visible, position finale, taille)
// est appliqué tout de suite ; seul l'effet visuel est animé. La logique de
// l'application et les tests ne dépendent donc jamais d'une animation.
// Chaque animation appartient au widget animé : détruite avec lui.
namespace Animations {

constexpr int FastMs = 160;   // apparition d'un bandeau, d'une pastille
constexpr int NormalMs = 220; // fondus de fenêtre, de conversation, de bulle

// Interrupteur général. Désactivées, les fonctions ci-dessous se contentent
// d'appliquer l'état final.
bool enabled();
void setEnabled(bool enabled);

// Fondu d'apparition d'un widget (opacité 0 → 1). Ignoré si un parent est
// déjà en train de s'animer : Qt gère mal deux effets graphiques imbriqués.
void fadeIn(QWidget *widget, int durationMs = NormalMs);

// Affiche une fenêtre avec un fondu (opacité de la fenêtre 0 → 1).
void fadeInWindow(QWidget *window, int durationMs = NormalMs);

// Affiche un widget en le dépliant de haut en bas (hauteur 0 → hauteur naturelle).
void reveal(QWidget *widget, int durationMs = FastMs);

// Le widget glisse vers son côté (gauche ou droite) sur quelques pixels.
// Agit sur les marges de sa disposition : la hauteur ne change pas.
void slideInto(QWidget *widget, Qt::Alignment side, int distance = 24, int durationMs = NormalMs);

// Secousse horizontale (refus, erreur), puis retour exact à sa place.
void shake(QWidget *widget);

// Halo lumineux bref autour du widget (attirer l'œil).
void glow(QWidget *widget, const QColor &color, int durationMs = 600);

} // namespace Animations

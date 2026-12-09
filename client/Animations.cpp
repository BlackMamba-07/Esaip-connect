#include "Animations.h"

#include <QGraphicsDropShadowEffect>
#include <QGraphicsOpacityEffect>
#include <QLayout>
#include <QPointer>
#include <QPropertyAnimation>
#include <QVariantAnimation>
#include <QWidget>
#include <QtMath>

namespace Animations {

namespace {

bool s_enabled = true;

// Vrai si un parent porte déjà un effet graphique (un fondu en cours).
bool parentHasEffect(const QWidget *widget)
{
    for (const QWidget *p = widget->parentWidget(); p; p = p->parentWidget()) {
        if (p->graphicsEffect())
            return true;
        if (p->isWindow())
            break;
    }
    return false;
}

// Retire l'effet en fin d'animation, s'il n'a pas été remplacé entre-temps.
// Un widget sans effet se dessine plus vite et peut à nouveau être animé.
void removeEffectWhenFinished(QAbstractAnimation *animation, QWidget *widget, QGraphicsEffect *effect)
{
    QPointer<QGraphicsEffect> guard(effect);
    QObject::connect(animation, &QAbstractAnimation::finished, widget, [widget, guard] {
        if (guard && widget->graphicsEffect() == guard)
            widget->setGraphicsEffect(nullptr);
    });
}

// Arrête une animation précédente du même type sur ce widget.
void stopPrevious(QWidget *widget, const QString &name)
{
    if (auto *previous = widget->findChild<QAbstractAnimation *>(name, Qt::FindDirectChildrenOnly)) {
        previous->setObjectName(QString()); // elle sera supprimée plus tard (deleteLater)
        previous->stop();
    }
}

} // namespace

bool enabled()
{
    return s_enabled;
}

void setEnabled(bool enabled)
{
    s_enabled = enabled;
}

void fadeIn(QWidget *widget, int durationMs)
{
    if (!widget || !s_enabled || parentHasEffect(widget))
        return;
    auto *effect = new QGraphicsOpacityEffect(widget);
    effect->setOpacity(0.0);
    widget->setGraphicsEffect(effect); // remplace (et supprime) un effet précédent

    auto *animation = new QPropertyAnimation(effect, "opacity", widget);
    animation->setDuration(durationMs);
    animation->setStartValue(0.0);
    animation->setEndValue(1.0);
    animation->setEasingCurve(QEasingCurve::OutCubic);
    removeEffectWhenFinished(animation, widget, effect);
    animation->start(QAbstractAnimation::DeleteWhenStopped);
}

void fadeInWindow(QWidget *window, int durationMs)
{
    if (!s_enabled) {
        window->setWindowOpacity(1.0);
        window->show();
        return;
    }
    window->setWindowOpacity(0.0);
    window->show();
    auto *animation = new QPropertyAnimation(window, "windowOpacity", window);
    animation->setDuration(durationMs);
    animation->setStartValue(0.0);
    animation->setEndValue(1.0);
    animation->setEasingCurve(QEasingCurve::OutCubic);
    animation->start(QAbstractAnimation::DeleteWhenStopped);
}

void reveal(QWidget *widget, int durationMs)
{
    const QString name = QStringLiteral("revealAnimation");
    stopPrevious(widget, name);
    if (!s_enabled) {
        widget->setMaximumHeight(QWIDGETSIZE_MAX);
        widget->show();
        return;
    }
    // Hauteur naturelle à la largeur disponible (texte sur plusieurs lignes).
    widget->ensurePolished();
    const int width = widget->parentWidget() ? widget->parentWidget()->width() : widget->width();
    const int height = widget->hasHeightForWidth() ? widget->heightForWidth(width)
                                                   : widget->sizeHint().height();
    widget->setMaximumHeight(0);
    widget->show();

    auto *animation = new QPropertyAnimation(widget, "maximumHeight", widget);
    animation->setObjectName(name);
    animation->setDuration(durationMs);
    animation->setStartValue(0);
    animation->setEndValue(qMax(height, 1));
    animation->setEasingCurve(QEasingCurve::OutCubic);
    // À la fin, plus aucune limite : la disposition reprend la main.
    QObject::connect(animation, &QAbstractAnimation::finished, widget,
                     [widget] { widget->setMaximumHeight(QWIDGETSIZE_MAX); });
    animation->start(QAbstractAnimation::DeleteWhenStopped);
}

void slideInto(QWidget *widget, Qt::Alignment side, int distance, int durationMs)
{
    QLayout *layout = widget->layout();
    if (!s_enabled || !layout)
        return;
    const QMargins base = layout->contentsMargins();
    const bool right = side & Qt::AlignRight;
    // Décalage vers le centre de la zone, puis retour vers son côté.
    auto apply = [layout, base, right](int offset) {
        QMargins m = base;
        if (right)
            m.setRight(base.right() + offset);
        else
            m.setLeft(base.left() + offset);
        layout->setContentsMargins(m);
    };
    apply(distance);

    auto *animation = new QVariantAnimation(widget);
    animation->setDuration(durationMs);
    animation->setStartValue(distance);
    animation->setEndValue(0);
    animation->setEasingCurve(QEasingCurve::OutCubic);
    QObject::connect(animation, &QVariantAnimation::valueChanged, widget,
                     [apply](const QVariant &value) { apply(value.toInt()); });
    QObject::connect(animation, &QAbstractAnimation::finished, widget, [apply] { apply(0); });
    animation->start(QAbstractAnimation::DeleteWhenStopped);
}

void shake(QWidget *widget)
{
    const QString name = QStringLiteral("shakeAnimation");
    if (!s_enabled || widget->findChild<QAbstractAnimation *>(name, Qt::FindDirectChildrenOnly))
        return; // une secousse à la fois, sinon la position de départ serait faussée

    // Position définitive d'abord (un message affiché peut changer la mise en page).
    if (QLayout *top = widget->window()->layout())
        top->activate();
    const QPoint base = widget->pos();

    auto *animation = new QVariantAnimation(widget);
    animation->setObjectName(name);
    animation->setDuration(360);
    animation->setStartValue(0.0);
    animation->setEndValue(1.0);
    // Sinusoïde amortie : 3 allers-retours de plus en plus petits.
    QObject::connect(animation, &QVariantAnimation::valueChanged, widget,
                     [widget, base](const QVariant &value) {
        const double t = value.toDouble();
        const int offset = qRound(10.0 * qSin(t * 6.0 * M_PI) * (1.0 - t));
        widget->move(base.x() + offset, base.y());
    });
    QObject::connect(animation, &QAbstractAnimation::finished, widget, [widget, base] {
        widget->move(base);
        // La disposition replace le widget au bon endroit, même si la fenêtre
        // a été redimensionnée pendant la secousse.
        if (QLayout *top = widget->window()->layout()) {
            top->invalidate();
            top->activate();
        }
    });
    animation->start(QAbstractAnimation::DeleteWhenStopped);
}

void glow(QWidget *widget, const QColor &color, int durationMs)
{
    if (!widget || !s_enabled || parentHasEffect(widget))
        return;
    auto *effect = new QGraphicsDropShadowEffect(widget);
    effect->setOffset(0, 0);
    effect->setColor(color);
    effect->setBlurRadius(0);
    widget->setGraphicsEffect(effect);

    // Le halo grandit vite puis s'éteint doucement.
    auto *animation = new QVariantAnimation(widget);
    animation->setDuration(durationMs);
    animation->setStartValue(0.0);
    animation->setKeyValueAt(0.35, 18.0);
    animation->setEndValue(0.0);
    QPointer<QGraphicsDropShadowEffect> guard(effect);
    QObject::connect(animation, &QVariantAnimation::valueChanged, widget, [guard](const QVariant &value) {
        if (guard)
            guard->setBlurRadius(value.toDouble());
    });
    removeEffectWhenFinished(animation, widget, effect);
    animation->start(QAbstractAnimation::DeleteWhenStopped);
}

} // namespace Animations

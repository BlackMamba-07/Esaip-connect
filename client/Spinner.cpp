#include "Spinner.h"

#include <QPainter>
#include <QVariantAnimation>

Spinner::Spinner(int diameter, QWidget *parent)
    : QWidget(parent)
    , m_rotation(new QVariantAnimation(this))
{
    setObjectName("spinner");
    setFixedSize(diameter, diameter);
    setAttribute(Qt::WA_TranslucentBackground); // seul l'arc est dessiné

    // Un tour complet en 0,9 s, indéfiniment.
    m_rotation->setStartValue(0);
    m_rotation->setEndValue(360);
    m_rotation->setDuration(900);
    m_rotation->setLoopCount(-1);
    connect(m_rotation, &QVariantAnimation::valueChanged, this, [this](const QVariant &value) {
        m_angle = value.toInt();
        update();
    });
}

void Spinner::setColor(const QColor &color)
{
    m_color = color;
    update();
}

bool Spinner::isSpinning() const
{
    return m_rotation->state() == QAbstractAnimation::Running;
}

void Spinner::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    const qreal penWidth = qMax(2.0, width() / 8.0);
    const QRectF circle = QRectF(rect()).adjusted(penWidth / 2, penWidth / 2, -penWidth / 2, -penWidth / 2);

    // Cercle de fond discret, puis l'arc qui tourne (angles en 1/16 de degré).
    QColor track = m_color;
    track.setAlpha(60);
    painter.setPen(QPen(track, penWidth));
    painter.drawEllipse(circle);
    painter.setPen(QPen(m_color, penWidth, Qt::SolidLine, Qt::RoundCap));
    painter.drawArc(circle, -m_angle * 16, 100 * 16);
}

void Spinner::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    m_rotation->start();
}

void Spinner::hideEvent(QHideEvent *event)
{
    QWidget::hideEvent(event);
    m_rotation->stop();
}

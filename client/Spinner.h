#pragma once

#include <QColor>
#include <QWidget>

class QVariantAnimation;

// Indicateur de chargement : un arc qui tourne. Il ne tourne que lorsqu'il
// est visible (aucun calcul inutile quand il est caché).
class Spinner : public QWidget
{
    Q_OBJECT

public:
    explicit Spinner(int diameter = 18, QWidget *parent = nullptr);

    void setColor(const QColor &color);
    bool isSpinning() const;

protected:
    void paintEvent(QPaintEvent *event) override;
    void showEvent(QShowEvent *event) override;
    void hideEvent(QHideEvent *event) override;

private:
    QVariantAnimation *m_rotation;
    int m_angle = 0;
    QColor m_color{0x81, 0xa4, 0xd0}; // couleur secondaire de la charte
};

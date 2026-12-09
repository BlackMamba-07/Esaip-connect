#include <QtTest>

#include <QGraphicsEffect>
#include <QLabel>
#include <QVBoxLayout>

#include "Animations.h"
#include "Spinner.h"

// Les animations ne changent que l'apparence : l'état final (visible, à sa
// place, taille libre, sans effet graphique) doit toujours être atteint.
class TestAnimations : public QObject
{
    Q_OBJECT

private slots:
    void init()
    {
        Animations::setEnabled(true);
    }

    void fadeInRemovesEffectWhenDone()
    {
        QWidget window;
        auto *label = new QLabel("Bonjour", &window);
        window.show();
        Animations::fadeIn(label, 50);
        QVERIFY(label->graphicsEffect() != nullptr);
        QTRY_VERIFY(label->graphicsEffect() == nullptr);
    }

    // Deux effets imbriqués s'affichent mal : l'enfant n'est pas animé.
    void nestedFadeIsSkipped()
    {
        QWidget window;
        auto *parent = new QWidget(&window);
        auto *child = new QLabel("x", parent);
        window.show();
        Animations::fadeIn(parent, 200);
        Animations::fadeIn(child, 200);
        QVERIFY(parent->graphicsEffect() != nullptr);
        QVERIFY(child->graphicsEffect() == nullptr);
    }

    void revealEndsWithoutHeightLimit()
    {
        QWidget window;
        auto *layout = new QVBoxLayout(&window);
        auto *notice = new QLabel("Avis");
        notice->hide();
        layout->addWidget(notice);
        window.show();
        Animations::reveal(notice, 50);
        QVERIFY(notice->isVisible()); // visible tout de suite
        QTRY_COMPARE(notice->maximumHeight(), QWIDGETSIZE_MAX);
    }

    void slideReturnsToOriginalMargins()
    {
        QWidget row;
        auto *layout = new QHBoxLayout(&row);
        layout->setContentsMargins(12, 2, 12, 2);
        layout->addWidget(new QLabel("bulle"));
        row.show();
        Animations::slideInto(&row, Qt::AlignRight, 24, 50);
        QCOMPARE(layout->contentsMargins().right(), 36); // décalée au départ
        QTRY_COMPARE(layout->contentsMargins(), QMargins(12, 2, 12, 2));
    }

    void shakeReturnsToPlace()
    {
        QWidget window;
        window.resize(400, 300);
        auto *layout = new QVBoxLayout(&window);
        auto *card = new QLabel("carte");
        layout->addWidget(card);
        window.show();
        layout->activate();
        const QPoint start = card->pos();
        Animations::shake(card);
        QTest::qWait(500);
        QCOMPARE(card->pos(), start);
    }

    void glowRemovesEffectWhenDone()
    {
        QWidget window;
        auto *badge = new QLabel("3", &window);
        window.show();
        Animations::glow(badge, Qt::white, 50);
        QVERIFY(badge->graphicsEffect() != nullptr);
        QTRY_VERIFY(badge->graphicsEffect() == nullptr);
    }

    // Interrupteur coupé : état final immédiat, aucun effet.
    void disabledAppliesFinalStateImmediately()
    {
        Animations::setEnabled(false);
        QWidget window;
        auto *layout = new QVBoxLayout(&window);
        auto *label = new QLabel("x");
        label->hide();
        layout->addWidget(label);
        window.show();

        Animations::fadeIn(label);
        Animations::reveal(label);
        QVERIFY(label->isVisible());
        QVERIFY(label->graphicsEffect() == nullptr);
        QCOMPARE(label->maximumHeight(), QWIDGETSIZE_MAX);

        QWidget other;
        Animations::fadeInWindow(&other);
        QVERIFY(other.isVisible());
        QCOMPARE(other.windowOpacity(), 1.0);
    }

    void spinnerTurnsOnlyWhenVisible()
    {
        QWidget window;
        auto *spinner = new Spinner(16, &window);
        spinner->hide();
        window.show();
        QVERIFY(!spinner->isSpinning());
        spinner->show();
        QVERIFY(spinner->isSpinning());
        spinner->hide();
        QVERIFY(!spinner->isSpinning());
    }
};

QTEST_MAIN(TestAnimations)
#include "tst_animations.moc"

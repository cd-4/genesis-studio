// SPDX-License-Identifier: MIT
// ScrollSpeed scales wheel and touchpad deltas, carrying sub-pixel movement forward.
#include "app/scrollspeed.h"

#include <QTest>
#include <QWheelEvent>
#include <QWindow>

using namespace director;

namespace {
class Recorder : public QWindow
{
public:
    QList<QPoint> pixels, angles;

protected:
    void wheelEvent(QWheelEvent *e) override
    {
        pixels << e->pixelDelta();
        angles << e->angleDelta();
        e->accept();
    }
};

void wheel(QWindow *w, QPoint pixels, QPoint angle)
{
    QWheelEvent e(QPointF(5, 5), QPointF(5, 5), pixels, angle, Qt::NoButton, Qt::NoModifier, Qt::ScrollUpdate, false);
    QCoreApplication::sendEvent(w, &e);
}
} // namespace

class TestScrollSpeed : public QObject
{
    Q_OBJECT
private slots:
    void scales()
    {
        ScrollSpeed speed;
        qApp->installEventFilter(&speed);
        Recorder w;

        wheel(&w, {0, 10}, {0, 120}); // factor 1: untouched
        QCOMPARE(w.pixels.last(), QPoint(0, 10));

        speed.setFactor(2.5);
        wheel(&w, {0, 10}, {0, 120});
        QCOMPARE(w.pixels.last(), QPoint(0, 25));
        QCOMPARE(w.angles.last(), QPoint(0, 300));

        // 1 px at 2.5x: 2, then 3 (the half pixel is carried), then 2...
        w.pixels.clear();
        for (int i = 0; i < 4; ++i)
            wheel(&w, {0, 1}, {0, 0});
        int total = 0;
        for (const QPoint &p : w.pixels)
            total += p.y();
        QCOMPARE(total, 10);
        qApp->removeEventFilter(&speed);
    }
};

QTEST_MAIN(TestScrollSpeed)
#include "tst_scrollspeed.moc"

// SPDX-License-Identifier: MIT
// ScrollSpeed scales wheel and touchpad deltas, carrying sub-pixel movement forward.
#include "app/scrollspeed.h"

#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTest>
#include <QWheelEvent>
#include <QWindow>

#include <memory>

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

// A touchpad frame as Qt delivers it on Wayland: pixel deltas inside a begin/end phase.
void pad(QWindow *w, QPointF pos, Qt::ScrollPhase phase, int dy, ulong time)
{
    QWheelEvent e(pos, pos, QPoint(0, dy), QPoint(0, dy * 3), Qt::NoButton, Qt::NoModifier, phase, false,
                  Qt::MouseEventSynthesizedBySystem);
    e.setTimestamp(time);
    QCoreApplication::sendEvent(w, &e);
}

const char *kPage = R"(
import QtQuick
Window {
    width: 400; height: 300
    Flickable {
        objectName: "page"
        anchors.fill: parent
        contentHeight: 2000
        Flickable {
            objectName: "box"
            y: 100; width: 400; height: 100
            contentHeight: 150
            clip: true
        }
    }
}
)";
} // namespace

class TestScrollSpeed : public QObject
{
    Q_OBJECT
private slots:
    void scales()
    {
        ScrollSpeed speed;
        speed.setFactor(1.0);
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

    // Touchpad gestures move the view under the pointer by exactly the finger distance, chain
    // to the outer view when the inner one hits its end, and coast after a fast lift.
    void touchpadScrollsDirectly()
    {
        ScrollSpeed speed;
        speed.setFactor(1.0);
        qApp->installEventFilter(&speed);
        QQmlEngine engine;
        QQmlComponent component(&engine);
        component.setData(kPage, QUrl());
        std::unique_ptr<QObject> obj(component.create());
        QVERIFY2(obj, qPrintable(component.errorString()));
        auto *window = qobject_cast<QQuickWindow *>(obj.get());
        QVERIFY(window);
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window));
        auto *page = window->findChild<QQuickItem *>("page");
        auto *box = window->findChild<QQuickItem *>("box");

        // Over the inner box: it scrolls first, a pixel at a time (no drag threshold)...
        const QPointF overBox(200, 150);
        pad(window, overBox, Qt::ScrollBegin, 0, 1000);
        pad(window, overBox, Qt::ScrollUpdate, -1, 1010);
        QCOMPARE(box->property("contentY").toReal(), 1.0);
        QCOMPARE(page->property("contentY").toReal(), 0.0);
        // ...until its 50 px run out, then the rest of the gesture moves the page.
        pad(window, overBox, Qt::ScrollUpdate, -60, 1020);
        QCOMPARE(box->property("contentY").toReal(), 50.0);
        pad(window, overBox, Qt::ScrollUpdate, -20, 1030);
        QCOMPARE(page->property("contentY").toReal(), 20.0);
        // Fingers stopped before lifting: no coasting.
        pad(window, overBox, Qt::ScrollEnd, 0, 1200);
        QCOMPARE(page->property("flicking").toBool(), false);

        // The scroll speed factor applies.
        speed.setFactor(2);
        const QPointF overPage(200, 250);
        pad(window, overPage, Qt::ScrollBegin, 0, 2000);
        pad(window, overPage, Qt::ScrollUpdate, -10, 2010);
        QCOMPARE(page->property("contentY").toReal(), 40.0);
        // A fast lift coasts on.
        pad(window, overPage, Qt::ScrollUpdate, -30, 2026);
        pad(window, overPage, Qt::ScrollUpdate, -30, 2042);
        pad(window, overPage, Qt::ScrollEnd, 0, 2050);
        QVERIFY(page->property("flicking").toBool());
        const qreal lifted = page->property("contentY").toReal();
        QTRY_VERIFY(page->property("contentY").toReal() > lifted + 50);
        // Touching the pad again stops it.
        pad(window, overPage, Qt::ScrollBegin, 0, 3000);
        QCOMPARE(page->property("flicking").toBool(), false);
        qApp->removeEventFilter(&speed);
    }
};

QTEST_MAIN(TestScrollSpeed)
#include "tst_scrollspeed.moc"

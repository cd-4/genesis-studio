// SPDX-License-Identifier: MIT
#include "media/graybox.h"

#include <QTest>

using namespace director;

namespace {
GrayTrack track(const QString &mode, QList<GrayKeyframe> keys)
{
    GrayTrack t;
    t.id = mode;
    t.mode = mode;
    t.keys = keys;
    return t;
}
bool isGray(const QImage &img, int x, int y)
{
    const QColor c = img.pixelColor(x, y);
    return c.alpha() == 255 && c.red() == 0x80 && c.green() == 0x80 && c.blue() == 0x80;
}
bool isClear(const QImage &img, int x, int y)
{
    return img.pixelColor(x, y).alpha() == 0;
}
} // namespace

class TestGraybox : public QObject
{
    Q_OBJECT
private slots:
    void interpolation()
    {
        const auto t = track(QStringLiteral("cover"), {{0, QRectF(0, 0, 0.2, 0.2)}, {2, QRectF(0.8, 0.4, 0.2, 0.4)}});
        QCOMPARE(t.boxAt(-1), QRectF(0, 0, 0.2, 0.2)); // holds before the first key
        QCOMPARE(t.boxAt(1), QRectF(0.4, 0.2, 0.2, 0.3));
        QCOMPARE(t.boxAt(5), QRectF(0.8, 0.4, 0.2, 0.4)); // holds after the last key
    }

    void activeRange()
    {
        auto t = track(QStringLiteral("cover"), {{0, QRectF(0, 0, 1, 1)}});
        t.start = 1;
        t.end = 2;
        QVERIFY(!t.activeAt(0.5));
        QVERIFY(t.activeAt(1.5));
        QVERIFY(!t.activeAt(2.5));
        t.end = -1;
        QVERIFY(t.activeAt(100));
    }

    void coverMask()
    {
        const auto t = track(QStringLiteral("cover"), {{0, QRectF(0.25, 0.25, 0.5, 0.5)}});
        const QImage m = Graybox::renderMask({t}, 0, QSize(100, 100));
        QVERIFY(isGray(m, 50, 50));
        QVERIFY(isClear(m, 5, 5));
        QVERIFY(isClear(m, 95, 95));
    }

    void revealMask()
    {
        auto a = track(QStringLiteral("reveal"), {{0, QRectF(0, 0, 0.3, 0.3)}});
        auto b = track(QStringLiteral("reveal"), {{0, QRectF(0.7, 0.7, 0.3, 0.3)}});
        const QImage m = Graybox::renderMask({a, b}, 0, QSize(100, 100));
        QVERIFY(isClear(m, 10, 10)); // inside reveal a
        QVERIFY(isClear(m, 90, 90)); // inside reveal b
        QVERIFY(isGray(m, 50, 50));  // everything else gray
    }

    void coverInsideReveal()
    {
        auto r = track(QStringLiteral("reveal"), {{0, QRectF(0, 0, 1, 1)}});
        auto c = track(QStringLiteral("cover"), {{0, QRectF(0.4, 0.4, 0.2, 0.2)}});
        const QImage m = Graybox::renderMask({r, c}, 0, QSize(100, 100));
        QVERIFY(isClear(m, 10, 10));
        QVERIFY(isGray(m, 50, 50));
    }

    void ellipse()
    {
        auto t = track(QStringLiteral("cover"), {{0, QRectF(0, 0, 1, 1)}});
        t.shape = QStringLiteral("ellipse");
        const QImage m = Graybox::renderMask({t}, 0, QSize(100, 100));
        QVERIFY(isGray(m, 50, 50));
        QVERIFY(isClear(m, 1, 1)); // corner outside the ellipse
    }

    void brushFollowsTheBox()
    {
        GrayTrack t;
        t.id = QStringLiteral("b");
        t.shape = QStringLiteral("brush");
        // A short horizontal stroke across the middle of the box.
        t.strokes.append({0.1, {QPointF(0.2, 0.5), QPointF(0.8, 0.5)}});
        t.keys = {{0, QRectF(0, 0, 0.5, 0.5)}, {1, QRectF(0.5, 0.5, 0.5, 0.5)}};
        QImage m = Graybox::renderMask({t}, 0, QSize(200, 200));
        QVERIFY(isGray(m, 50, 50));   // stroke within the top-left box
        QVERIFY(isClear(m, 50, 10));  // above the stroke
        QVERIFY(isClear(m, 150, 150));
        m = Graybox::renderMask({t}, 1, QSize(200, 200));
        QVERIFY(isGray(m, 150, 150)); // moved with the box
        QVERIFY(isClear(m, 50, 50));

        // Reveal brush keeps only the painted area.
        t.mode = QStringLiteral("reveal");
        m = Graybox::renderMask({t}, 0, QSize(200, 200));
        QVERIFY(isClear(m, 50, 50));
        QVERIFY(isGray(m, 150, 150));

        const auto back = Graybox::tracksFromJson(Graybox::tracksToJson({t}));
        QCOMPARE(back[0].strokes.size(), 1);
        QCOMPARE(back[0].strokes[0].points.size(), 2);
    }

    void inactiveTrackDrawsNothing()
    {
        auto t = track(QStringLiteral("reveal"), {{0, QRectF(0, 0, 0.1, 0.1)}});
        t.start = 5;
        const QImage m = Graybox::renderMask({t}, 0, QSize(50, 50));
        QVERIFY(isClear(m, 25, 25));
    }

    void setKeyAndJson()
    {
        GrayTrack t;
        t.id = QStringLiteral("x");
        Graybox::setKey(t, 1.0, QRectF(0.1, 0.1, 0.2, 0.2));
        Graybox::setKey(t, 0.0, QRectF(0, 0, 0.2, 0.2));
        Graybox::setKey(t, 1.004, QRectF(0.5, 0.5, 0.2, 0.2)); // replaces the key at 1.0
        QCOMPARE(t.keys.size(), 2);
        QCOMPARE(t.keys[0].t, 0.0);
        QCOMPARE(t.keys[1].box.x(), 0.5);
        Graybox::setKey(t, 2, QRectF(0, 0, 0, 0)); // clamped to a minimum size
        QVERIFY(t.keys.last().box.width() > 0);

        const auto back = Graybox::tracksFromJson(Graybox::tracksToJson({t}));
        QCOMPARE(back.size(), 1);
        QCOMPARE(back[0].keys.size(), 3);
        QCOMPARE(back[0].boxAt(0.5), t.boxAt(0.5));

        const auto boxes = Graybox::boxesAt({t}, 0);
        QCOMPARE(boxes.size(), 1);
        QCOMPARE(boxes[0].toObject().value(QStringLiteral("trackId")).toString(), QStringLiteral("x"));
    }
};

QTEST_MAIN(TestGraybox)
#include "tst_graybox.moc"

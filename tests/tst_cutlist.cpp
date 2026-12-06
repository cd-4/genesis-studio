// SPDX-License-Identifier: MIT
#include "core/cutlist.h"

#include <QTest>

using namespace director;

namespace {
QJsonArray takes()
{
    return {QJsonObject{{QStringLiteral("id"), QStringLiteral("take-001")}, {QStringLiteral("in"), 0.5}, {QStringLiteral("out"), 3.0}},
            QJsonObject{{QStringLiteral("id"), QStringLiteral("take-002")}}};
}
QString id(const QJsonArray &a, int i) { return a[i].toObject().value(QStringLiteral("id")).toString(); }
double num(const QJsonArray &a, int i, const char *k) { return a[i].toObject().value(QLatin1String(k)).toDouble(); }
} // namespace

class TestCutList : public QObject
{
    Q_OBJECT
private slots:
    void implicitCutUsesSelectedTake()
    {
        QJsonObject scene{{QStringLiteral("selectedTake"), QStringLiteral("take-001")}};
        const auto cut = Cut::effective(scene, takes());
        QCOMPARE(cut.size(), 1);
        QCOMPARE(id(cut, 0), QStringLiteral("auto"));
        QCOMPARE(num(cut, 0, "in"), 0.5);
        QCOMPARE(num(cut, 0, "out"), 3.0);
        QVERIFY(Cut::isImplicit(scene));
        QVERIFY(Cut::effective(QJsonObject{}, takes()).isEmpty());
    }

    void explicitCutDropsMissingTakes()
    {
        QJsonObject scene{{QStringLiteral("clips"), QJsonArray{Cut::makeClip(QStringLiteral("take-002")), Cut::makeClip(QStringLiteral("gone"))}}};
        const auto cut = Cut::effective(scene, takes());
        QCOMPARE(cut.size(), 1);
        QCOMPARE(cut[0].toObject().value(QStringLiteral("take")).toString(), QStringLiteral("take-002"));
    }

    void splitTrimMoveRemove()
    {
        QJsonArray clips{Cut::makeClip(QStringLiteral("take-001")), Cut::makeClip(QStringLiteral("take-002"), 1, 4)};
        const QString a = id(clips, 0), b = id(clips, 1);
        QCOMPARE(Cut::length(clips[0].toObject(), 5), 5.0);

        auto split = Cut::split(clips, b, 2.5, 6);
        QCOMPARE(split.size(), 3);
        QCOMPARE(num(split, 1, "out"), 2.5);
        QCOMPARE(num(split, 2, "in"), 2.5);
        QCOMPARE(num(split, 2, "out"), 4.0);
        QVERIFY(id(split, 2) != b);
        QCOMPARE(Cut::split(clips, b, 1.01, 6).size(), 2); // too close to the edge: no-op
        QCOMPARE(Cut::split(clips, b, 9, 6).size(), 2);

        auto trimmed = Cut::trim(clips, a, 1, 99, 5);
        QCOMPARE(num(trimmed, 0, "in"), 1.0);
        QCOMPARE(num(trimmed, 0, "out"), 5.0); // clamped to the take
        trimmed = Cut::trim(clips, a, 3, 2, 5);  // out before in: kept at minimum length
        QVERIFY(num(trimmed, 0, "out") > num(trimmed, 0, "in"));

        const auto moved = Cut::move(clips, a, 5);
        QCOMPARE(id(moved, 1), a);
        QCOMPARE(Cut::remove(clips, a).size(), 1);
        const auto inserted = Cut::insertAfter(clips, a, Cut::makeClip(QStringLiteral("take-003")));
        QCOMPARE(inserted[1].toObject().value(QStringLiteral("take")).toString(), QStringLiteral("take-003"));
        QCOMPARE(Cut::insertAfter(clips, QString(), Cut::makeClip(QStringLiteral("x"))).size(), 3);
    }
};

QTEST_GUILESS_MAIN(TestCutList)
#include "tst_cutlist.moc"

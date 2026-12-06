// SPDX-License-Identifier: MIT
#include "core/project.h"
#include "prompt/promptcomposer.h"
#include "prompt/templatestore.h"

#include <QFile>
#include <QJsonArray>
#include <QTemporaryDir>
#include <QTest>

using namespace director;

class TestPromptComposer : public QObject
{
    Q_OBJECT

    QTemporaryDir m_tmp;
    Project m_p;
    TemplateStore m_templates;

    void touch(const QString &rel)
    {
        QFile f(m_p.abs(rel));
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("x");
    }

private slots:
    void initTestCase()
    {
        QVERIFY(m_p.create(m_tmp.filePath(QStringLiteral("p")), QStringLiteral("Test")));
        m_templates.setProjectRoot(m_p.root());
        QVERIFY(!TemplateStore::builtInNames().isEmpty());

        auto vibe = m_p.vibe();
        vibe.insert(QStringLiteral("text"), QStringLiteral("Film noir, black and white."));
        vibe.insert(QStringLiteral("refs"), QJsonArray{QStringLiteral("vibe/refs/mood.png")});
        m_p.setVibe(vibe);
        touch(QStringLiteral("vibe/refs/mood.png"));

        const QString bill = m_p.addCharacter(QStringLiteral("Bill"), QStringLiteral("Tall man, grey trench coat."));
        auto c = m_p.character(bill);
        c.insert(QStringLiteral("sheet"), QStringLiteral("characters/bill/history/base.png"));
        m_p.saveCharacter(c);
        const QString court = m_p.addOutfit(bill, QStringLiteral("Courtroom Attire"), QStringLiteral("Navy suit"));
        auto o = m_p.outfit(bill, court);
        o.insert(QStringLiteral("sheet"), QStringLiteral("characters/bill/outfits/courtroom-attire/history/s.png"));
        m_p.saveOutfit(bill, o);
        m_p.addOutfit(bill, QStringLiteral("Snow Attire"), QStringLiteral("Parka")); // no sheet yet

        m_p.addCharacter(QStringLiteral("Ann"), QStringLiteral("Short, red hair.")); // no sheet

        const QString loc = m_p.addLocation(QStringLiteral("Courthouse"), QStringLiteral("Marble hall."));
        auto l = m_p.location(loc);
        l.insert(QStringLiteral("refs"), QJsonArray{QStringLiteral("locations/courthouse/refs/a.png"), QStringLiteral("locations/courthouse/refs/b.png")});
        m_p.saveLocation(l);
    }

    void sceneStructure()
    {
        const QString s = m_p.addScene(QStringLiteral("Opening"), QStringLiteral("@Bill:courtroom paces while Ann watches."));
        auto scene = m_p.scene(s);
        scene.insert(QStringLiteral("location"), QStringLiteral("courthouse"));
        scene.insert(QStringLiteral("dialogue"), QJsonArray{QJsonObject{{QStringLiteral("character"), QStringLiteral("bill")}, {QStringLiteral("line"), QStringLiteral("Order!")}}});
        m_p.saveScene(scene);

        PromptComposer composer(m_p, m_templates);
        const PromptBundle b = composer.composeScene(m_p.scene(s), {8, false});
        const QString t = b.text;
        // The structure from APP.md.
        const int iv = t.indexOf(QLatin1String("VIBE:")), ic = t.indexOf(QLatin1String("CHARACTERS:")),
                  is = t.indexOf(QLatin1String("SETTING:")), isc = t.indexOf(QLatin1String("SCENE:"));
        QVERIFY2(iv >= 0 && iv < ic && ic < is && is < isc, qPrintable(t));
        QVERIFY(t.contains(QLatin1String("Film noir")));
        QVERIFY(t.contains(QLatin1String("Bill (wearing: Navy suit)")));
        QVERIFY(t.contains(QLatin1String("reference image 1")));
        QVERIFY(t.contains(QLatin1String("Courthouse: Marble hall.")));
        QVERIFY(t.contains(QLatin1String("See reference image(s) 2, 3")));
        QVERIFY(t.contains(QLatin1String("Bill paces while Ann watches."))); // @tag cleaned
        QVERIFY(t.contains(QLatin1String("Bill: \"Order!\"")));
        QVERIFY(!t.contains(QLatin1String("{{")));

        // Reference order: character sheets, then location, then vibe.
        QCOMPARE(b.refs.size(), 4);
        QCOMPARE(b.refs[0].path, QStringLiteral("characters/bill/outfits/courtroom-attire/history/s.png"));
        QCOMPARE(b.refs[0].role, QStringLiteral("character"));
        QCOMPARE(b.refs[1].role, QStringLiteral("location"));
        QCOMPARE(b.refs[3].role, QStringLiteral("vibe"));
        // Ann has no sheet: warned, still in the cast as text.
        QVERIFY(std::any_of(b.warnings.cbegin(), b.warnings.cend(), [](const QString &w) { return w.contains(QLatin1String("Ann")); }));
        QCOMPARE(b.cast.size(), 2);
    }

    void refLimitTrimsLowestPriority()
    {
        PromptComposer composer(m_p, m_templates);
        const PromptBundle b = composer.composeScene(m_p.scene(QStringLiteral("opening")), {2, false});
        QCOMPARE(b.refs.size(), 2);
        QCOMPARE(b.refs[0].role, QStringLiteral("character"));
        QVERIFY(b.text.contains(QLatin1String("See reference image(s) 2.")));
        QVERIFY(std::any_of(b.warnings.cbegin(), b.warnings.cend(), [](const QString &w) { return w.contains(QLatin1String("at most 2")); }));
    }

    void outfitFallsBackToBaseSheet()
    {
        PromptComposer composer(m_p, m_templates);
        QJsonObject scene{{QStringLiteral("description"), QStringLiteral("@Bill:snow in the cold")}};
        const PromptBundle b = composer.composeScene(scene, {8, false});
        QCOMPARE(b.refs.first().path, QStringLiteral("characters/bill/history/base.png"));
        QVERIFY(std::any_of(b.warnings.cbegin(), b.warnings.cend(), [](const QString &w) { return w.contains(QLatin1String("Outfit sheet")); }));
    }

    void explicitCastMergesWithMentions()
    {
        PromptComposer composer(m_p, m_templates);
        QJsonObject scene{{QStringLiteral("description"), QStringLiteral("Ann reads. @Bill:courtroom enters.")},
                          {QStringLiteral("cast"), QJsonArray{QJsonObject{{QStringLiteral("character"), QStringLiteral("bill")}, {QStringLiteral("outfit"), QString()}}}}};
        const auto cast = composer.resolveCast(scene);
        QCOMPARE(cast.size(), 2);
        QCOMPARE(cast[0].toObject().value(QStringLiteral("character")).toString(), QStringLiteral("bill"));
        QCOMPARE(cast[0].toObject().value(QStringLiteral("outfit")).toString(), QStringLiteral("courtroom-attire"));
        QCOMPARE(cast[0].toObject().value(QStringLiteral("source")).toString(), QStringLiteral("cast"));
        QCOMPARE(cast[1].toObject().value(QStringLiteral("source")).toString(), QStringLiteral("mention"));
    }

    void characterSheetAndOutfit()
    {
        PromptComposer composer(m_p, m_templates);
        const PromptBundle sheet = composer.composeCharacterSheet(QStringLiteral("bill"), {8, false});
        QVERIFY(sheet.text.contains(QLatin1String("FRONT view")));
        QVERIFY(sheet.text.contains(QLatin1String("Tall man, grey trench coat.")));
        QVERIFY(sheet.text.contains(QLatin1String("Film noir")));

        const PromptBundle outfit = composer.composeOutfit(QStringLiteral("bill"), QStringLiteral("snow-attire"), {8, false});
        QCOMPARE(outfit.refs.size(), 1);
        QCOMPARE(outfit.refs[0].path, QStringLiteral("characters/bill/history/base.png"));
        QVERIFY(outfit.text.contains(QLatin1String("Parka")));

        const PromptBundle noBase = composer.composeOutfit(QStringLiteral("ann"), QStringLiteral("nothing"), {8, false});
        QVERIFY(!noBase.warnings.isEmpty());
    }

    void performances()
    {
        const QString perf = m_p.addPerformance(QStringLiteral("Shrug"), {});
        auto p = m_p.performance(perf);
        p.insert(QStringLiteral("video"), QStringLiteral("performances/shrug/source.mp4"));
        p.insert(QStringLiteral("frames"), QJsonArray{QStringLiteral("performances/shrug/frames/frame-01.png")});
        m_p.savePerformance(p);
        QJsonObject scene{{QStringLiteral("description"), QStringLiteral("Bill shrugs.")},
                          {QStringLiteral("performances"), QJsonArray{QJsonObject{{QStringLiteral("performance"), perf}, {QStringLiteral("character"), QStringLiteral("bill")}}}}};
        PromptComposer composer(m_p, m_templates);
        const auto withVideo = composer.composeScene(scene, {8, true});
        QCOMPARE(withVideo.refVideo, QStringLiteral("performances/shrug/source.mp4"));
        QVERIFY(withVideo.text.contains(QLatin1String("PERFORMANCE:")));
        const auto frames = composer.composeScene(scene, {8, false});
        QVERIFY(frames.refVideo.isEmpty());
        QVERIFY(std::any_of(frames.refs.cbegin(), frames.refs.cend(), [](const RefImage &r) { return r.role == QLatin1String("pose"); }));
    }

    void grayboxEdit()
    {
        PromptComposer composer(m_p, m_templates);
        QJsonObject edit{{QStringLiteral("instruction"), QStringLiteral("Replace the cup with @Bill's hat")}};
        const auto b = composer.composeGrayboxEdit(m_p.scene(QStringLiteral("opening")), edit, QStringLiteral("scenes/opening/edits/e.mp4"), {4, true});
        QCOMPARE(b.refVideo, QStringLiteral("scenes/opening/edits/e.mp4"));
        QCOMPARE(b.refVideoRole, QStringLiteral("graybox"));
        QVERIFY(b.text.contains(QLatin1String("#808080")));
        QVERIFY(b.text.contains(QLatin1String("Replace the cup with Bill's hat")));
        const auto bad = composer.composeGrayboxEdit(m_p.scene(QStringLiteral("opening")), edit, QStringLiteral("x.mp4"), {4, false});
        QVERIFY(!bad.warnings.isEmpty());
    }

    void projectTemplateOverride()
    {
        QVERIFY(m_templates.saveOverride(QStringLiteral("location.image.tmpl"), QStringLiteral("CUSTOM {{name}}"), true));
        QCOMPARE(m_templates.source(QStringLiteral("location.image.tmpl")), QStringLiteral("project"));
        PromptComposer composer(m_p, m_templates);
        QCOMPARE(composer.composeLocation(QStringLiteral("courthouse"), {8, false}).text, QStringLiteral("CUSTOM Courthouse\n"));
        QVERIFY(m_templates.resetOverride(QStringLiteral("location.image.tmpl"), true));
        QCOMPARE(m_templates.source(QStringLiteral("location.image.tmpl")), QStringLiteral("built-in"));
        QVERIFY(m_templates.load(QStringLiteral("../etc/passwd")).isEmpty());
    }

    void bundleRoundTrip()
    {
        PromptComposer composer(m_p, m_templates);
        const auto b = composer.composeScene(m_p.scene(QStringLiteral("opening")), {8, false});
        const auto back = PromptBundle::fromJson(b.toJson());
        QCOMPARE(back.text, b.text);
        QCOMPARE(back.refs.size(), b.refs.size());
        QCOMPARE(back.refs[0].label, b.refs[0].label);
    }
};

QTEST_GUILESS_MAIN(TestPromptComposer)
#include "tst_promptcomposer.moc"

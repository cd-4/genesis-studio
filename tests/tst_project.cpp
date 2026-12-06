// SPDX-License-Identifier: MIT
#include "core/jsonio.h"
#include "core/project.h"
#include "core/slug.h"

#include <QFile>
#include <QJsonArray>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace director;

class TestProject : public QObject
{
    Q_OBJECT
private slots:
    void slugs()
    {
        QCOMPARE(slugify(QStringLiteral("Bill O'Reilly Jr.")), QStringLiteral("bill-o-reilly-jr"));
        QCOMPARE(slugify(QStringLiteral("Café Noir")), QStringLiteral("cafe-noir"));
        QCOMPARE(slugify(QStringLiteral("!!!")), QStringLiteral("untitled"));
        QCOMPARE(uniqueSlug(QStringLiteral("Bill"), [](const QString &s) { return s == QLatin1String("bill") || s == QLatin1String("bill-2"); }),
                 QStringLiteral("bill-3"));
    }

    void createAndReopen()
    {
        QTemporaryDir tmp;
        const QString dir = tmp.filePath(QStringLiteral("film"));
        {
            Project p;
            QString err;
            QVERIFY2(p.create(dir, QStringLiteral("My Film"), &err), qPrintable(err));
            QCOMPARE(p.name(), QStringLiteral("My Film"));
            QVERIFY(QFile::exists(dir + QStringLiteral("/project.json")));
            QVERIFY(!p.create(dir, QStringLiteral("again"), &err)); // refuses to overwrite

            auto vibe = p.vibe();
            vibe.insert(QStringLiteral("text"), QStringLiteral("Noir"));
            p.setVibe(vibe);

            const QString bill = p.addCharacter(QStringLiteral("Bill"), QStringLiteral("Tall"));
            QCOMPARE(bill, QStringLiteral("bill"));
            QCOMPARE(p.addCharacter(QStringLiteral("Bill")), QStringLiteral("bill-2"));
            QCOMPARE(p.addOutfit(bill, QStringLiteral("Courtroom Attire"), QStringLiteral("suit")), QStringLiteral("courtroom-attire"));
            QVERIFY(p.addOutfit(QStringLiteral("nobody"), QStringLiteral("x")).isEmpty());
            p.addLocation(QStringLiteral("Courthouse"), QStringLiteral("marble"));
            const QString s1 = p.addScene(QStringLiteral("Opening"));
            const QString s2 = p.addScene(QStringLiteral("Verdict"));
            QCOMPARE(p.scenes().first().value(QStringLiteral("slug")).toString(), s1);
            p.moveScene(s2, 0);
            QCOMPARE(p.scenes().first().value(QStringLiteral("slug")).toString(), s2);

            // A take moves its video into the scene folder and becomes the selected take.
            const QString video = tmp.filePath(QStringLiteral("clip.mp4"));
            QFile f(video);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write("not really a video");
            f.close();
            const QString take = p.addTake(s1, video, {{QStringLiteral("model"), QStringLiteral("x")}});
            QCOMPARE(take, QStringLiteral("take-001"));
            QVERIFY(!QFile::exists(video));
            QCOMPARE(p.scene(s1).value(QStringLiteral("selectedTake")).toString(), take);
            QVERIFY(QFile::exists(p.abs(p.take(s1, take).value(QStringLiteral("video")).toString())));
            QCOMPARE(p.addTake(s1, {}, {}), QStringLiteral("take-002"));
            QCOMPARE(p.addEdit(s1, take), QStringLiteral("edit-001"));
        }
        {
            Project p;
            QVERIFY(p.open(dir));
            QCOMPARE(p.vibe().value(QStringLiteral("text")).toString(), QStringLiteral("Noir"));
            QCOMPARE(p.characters().size(), 2);
            const auto bill = p.character(QStringLiteral("bill"));
            QCOMPARE(bill.value(QStringLiteral("description")).toString(), QStringLiteral("Tall"));
            QCOMPARE(bill.value(QStringLiteral("outfits")).toArray().size(), 1);
            QCOMPARE(p.locations().size(), 1);
            QCOMPARE(p.scenes().first().value(QStringLiteral("title")).toString(), QStringLiteral("Verdict"));
            const auto opening = p.scene(QStringLiteral("opening"));
            QCOMPARE(opening.value(QStringLiteral("takes")).toArray().size(), 2);
            QCOMPARE(opening.value(QStringLiteral("edits")).toArray().size(), 1);

            // Removing the selected take selects the remaining one.
            QVERIFY(p.removeTake(QStringLiteral("opening"), QStringLiteral("take-001")));
            QCOMPARE(p.scene(QStringLiteral("opening")).value(QStringLiteral("selectedTake")).toString(), QStringLiteral("take-002"));
            QVERIFY(p.removeCharacter(QStringLiteral("bill")));
            QVERIFY(!QFile::exists(dir + QStringLiteral("/characters/bill")));
            QVERIFY(p.outfits(QStringLiteral("bill")).isEmpty());
        }
    }

    void jsonOnDiskIsReadable()
    {
        QTemporaryDir tmp;
        Project p;
        QVERIFY(p.create(tmp.path(), QStringLiteral("x")));
        p.addCharacter(QStringLiteral("Ann"));
        const auto onDisk = readJsonObject(tmp.filePath(QStringLiteral("characters/ann/character.json")));
        QCOMPARE(onDisk.value(QStringLiteral("name")).toString(), QStringLiteral("Ann"));
        QVERIFY(!onDisk.contains(QStringLiteral("slug")));    // the folder name is the slug
        QVERIFY(!onDisk.contains(QStringLiteral("outfits"))); // outfits live in their own files
        QCOMPARE(onDisk.value(QStringLiteral("schemaVersion")).toInt(), Project::SchemaVersion);
    }

    void rejectsNewerSchemaAndGarbage()
    {
        QTemporaryDir tmp;
        QVERIFY(writeJsonObject(tmp.filePath(QStringLiteral("project.json")), {{QStringLiteral("name"), QStringLiteral("future")}, {QStringLiteral("schemaVersion"), 999}}));
        Project p;
        QString err;
        QVERIFY(!p.open(tmp.path(), &err));
        QVERIFY(err.contains(QLatin1String("newer")));
        QTemporaryDir empty;
        QVERIFY(!p.open(empty.path(), &err));
    }

    void containedPathsOnly()
    {
        QTemporaryDir tmp;
        Project p;
        QVERIFY(p.create(tmp.filePath(QStringLiteral("proj")), QStringLiteral("x")));
        QFile inside(p.abs(QStringLiteral("vibe/refs/a.png")));
        QVERIFY(inside.open(QIODevice::WriteOnly));
        inside.close();
        QFile outside(tmp.filePath(QStringLiteral("secret.txt")));
        QVERIFY(outside.open(QIODevice::WriteOnly));
        outside.close();

        QVERIFY(!p.containedAbs(QStringLiteral("vibe/refs/a.png")).isEmpty());
        QVERIFY(p.containedAbs(QStringLiteral("../secret.txt")).isEmpty());
        QVERIFY(p.containedAbs(outside.fileName()).isEmpty());
        QVERIFY(p.containedAbs(QStringLiteral("vibe/../../secret.txt")).isEmpty());
        QVERIFY(p.containedAbs(QString()).isEmpty());
        QVERIFY(!p.removeContained(QStringLiteral("../secret.txt")));
        QVERIFY(QFile::exists(outside.fileName()));
        QVERIFY(p.removeContained(QStringLiteral("vibe/refs/a.png")));

        // A take whose JSON points outside the project never deletes that file.
        const QString s = p.addScene(QStringLiteral("S"));
        const QString t = p.addTake(s, {}, {});
        auto take = p.take(s, t);
        take.insert(QStringLiteral("video"), outside.fileName());
        p.saveTake(s, take);
        QVERIFY(p.removeTake(s, t));
        QVERIFY(QFile::exists(outside.fileName()));
    }

    void changedSignal()
    {
        QTemporaryDir tmp;
        Project p;
        QVERIFY(p.create(tmp.path(), QStringLiteral("x")));
        QSignalSpy spy(&p, &Project::changed);
        p.addLocation(QStringLiteral("Street"));
        QVERIFY(spy.count() >= 1);
    }
};

QTEST_GUILESS_MAIN(TestProject)
#include "tst_project.moc"

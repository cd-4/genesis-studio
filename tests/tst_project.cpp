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

    void undoRedo()
    {
        QTemporaryDir tmp;
        Project p;
        QVERIFY(p.create(tmp.filePath(QStringLiteral("proj")), QStringLiteral("x")));
        QVERIFY(!p.canUndo());

        const QString bill = p.addCharacter(QStringLiteral("Bill"));
        p.endStep();
        auto c = p.character(bill);
        c.insert(QStringLiteral("description"), QStringLiteral("tall"));
        p.saveCharacter(c);
        p.setStepLabel(QStringLiteral("Describe Bill"));
        p.endStep();
        QCOMPARE(p.undoLabel(), QStringLiteral("Describe Bill"));

        QVERIFY(p.undo());
        QCOMPARE(p.character(bill).value(QStringLiteral("description")).toString(), QString());
        QVERIFY(p.canRedo());
        QVERIFY(p.redo());
        QCOMPARE(p.character(bill).value(QStringLiteral("description")).toString(), QStringLiteral("tall"));
        QVERIFY(p.undo());
        QVERIFY(p.undo());
        QVERIFY(p.character(bill).isEmpty()); // creation undone
        QVERIFY(!QFile::exists(p.abs(QStringLiteral("characters/bill/character.json"))));

        // A new change clears the redo stack.
        p.addLocation(QStringLiteral("Street"));
        p.endStep();
        QVERIFY(!p.canRedo());
    }

    void undoRestoresDeletedMedia()
    {
        QTemporaryDir tmp;
        Project p;
        QVERIFY(p.create(tmp.filePath(QStringLiteral("proj")), QStringLiteral("x")));
        const QString s = p.addScene(QStringLiteral("S"));
        QFile v(tmp.filePath(QStringLiteral("v.mp4")));
        QVERIFY(v.open(QIODevice::WriteOnly));
        v.write("video");
        v.close();
        const QString t = p.addTake(s, v.fileName(), {});
        p.endStep();
        const QString video = p.abs(p.take(s, t).value(QStringLiteral("video")).toString());
        QVERIFY(QFile::exists(video));

        QVERIFY(p.removeTake(s, t));
        p.endStep();
        QVERIFY(!QFile::exists(video));
        QVERIFY(p.undo());
        QVERIFY(QFile::exists(video)); // back from .director/trash
        QVERIFY(!p.take(s, t).isEmpty());
        QCOMPARE(p.scene(s).value(QStringLiteral("selectedTake")).toString(), t);

        // Deleting a whole scene folder is undoable too.
        QVERIFY(p.removeScene(s));
        p.endStep();
        QVERIFY(p.scene(s).isEmpty());
        QVERIFY(p.undo());
        QVERIFY(!p.scene(s).isEmpty());
        QVERIFY(QFile::exists(video));
    }

    void takeNumbersOnlyGoUp()
    {
        QTemporaryDir tmp;
        Project p;
        QVERIFY(p.create(tmp.filePath(QStringLiteral("proj")), QStringLiteral("x")));
        const QString s = p.addScene(QStringLiteral("S"));
        // addTake moves the video into the project, so each take gets a fresh file.
        int files = 0;
        const auto video = [&] {
            const QString f = tmp.filePath(QStringLiteral("v%1.mp4").arg(++files));
            QFile v(f);
            if (v.open(QIODevice::WriteOnly))
                v.write("video");
            return f;
        };
        QStringList made;
        for (int i = 0; i < 3; ++i)
            made << p.addTake(s, video(), {});
        p.endStep();
        QCOMPARE(made, (QStringList{QStringLiteral("take-001"), QStringLiteral("take-002"), QStringLiteral("take-003")}));
        QVERIFY(p.removeTake(s, QStringLiteral("take-003")));
        QVERIFY(p.removeTake(s, QStringLiteral("take-002")));
        p.endStep();
        // Deleted numbers are not reused.
        QCOMPARE(p.addTake(s, video(), {}), QStringLiteral("take-004"));
        p.endStep();
        QCOMPARE(p.scene(s).value(QStringLiteral("nextTake")).toInt(), 5);

        // An older project without the counter: the highest number ever used still counts,
        // including deleted takes waiting in the trash.
        QVERIFY(p.removeTake(s, QStringLiteral("take-004")));
        p.endStep();
        auto sc = p.scene(s);
        sc.remove(QStringLiteral("nextTake"));
        p.saveScene(sc);
        p.endStep();
        Project reopened;
        QVERIFY(reopened.open(tmp.filePath(QStringLiteral("proj"))));
        QVERIFY(!reopened.scene(s).contains(QStringLiteral("nextTake")));
        QCOMPARE(reopened.addTake(s, video(), {}), QStringLiteral("take-005"));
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

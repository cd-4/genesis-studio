// SPDX-License-Identifier: MIT
// End-to-end: drives the Director controller (the same object the UI uses) through the whole
// workflow with the offline mock provider.
#include "app/director.h"
#include "chat/chatsession.h"
#include "core/project.h"
#include "jobs/job.h"
#include "jobs/jobqueue.h"
#include "media/mediaservice.h"
#include "secrets/secretstore.h"

#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace director;

class TestWorkflow : public QObject
{
    Q_OBJECT
    QTemporaryDir m_tmp;
    std::unique_ptr<Director> m_app;
    QString m_root;

    Job::Status waitJob(const QString &id)
    {
        if (id.isEmpty())
            return Job::Status::Failed;
        Job *j = m_app->jobQueue()->job(id);
        if (!j)
            return Job::Status::Failed;
        if (!QTest::qWaitFor([j] { return !j->isActive(); }, 60000))
            return Job::Status::Running;
        // Let the finished handler (which moves files into the project) run.
        QCoreApplication::processEvents();
        if (j->status() == Job::Status::Failed)
            qWarning() << "job failed:" << j->error();
        return j->status();
    }

private slots:
    void initTestCase()
    {
        QCoreApplication::setOrganizationName(QStringLiteral("cd-4-tests"));
        QCoreApplication::setApplicationName(QStringLiteral("director-tests"));
        // Never reach a real provider from the tests, whatever keys the environment has.
        for (const QString &id : {QStringLiteral("openrouter"), QStringLiteral("google"), QStringLiteral("xai"), QStringLiteral("runware"),
                                  QStringLiteral("runway"), QStringLiteral("elevenlabs")}) {
            qunsetenv(SecretStore::envName(id).toUtf8().constData());
            for (const QString &var : SecretStore::commonEnvNames(id))
                qunsetenv(var.toUtf8().constData());
        }
        m_app = std::make_unique<Director>(m_tmp.filePath(QStringLiteral("config")));
        // DIRECTOR_WORKFLOW_DIR keeps the generated project around (handy for screenshots).
        const QString keep = qEnvironmentVariable("DIRECTOR_WORKFLOW_DIR");
        m_root = keep.isEmpty() ? m_tmp.filePath(QStringLiteral("Noir Film")) : keep;
        QVERIFY(m_app->createProjectAt(m_root, QStringLiteral("Noir Film")));
        QVERIFY(m_app->projectOpen());
        for (const char *cap : {"image", "imageEdit", "video", "videoEdit", "videoExtend", "voice", "stt", "chat"}) {
            const QString c = QLatin1String(cap);
            m_app->setDefaultModel(c, QStringLiteral("mock:") + (c == QLatin1String("imageEdit") ? QStringLiteral("mock-image")
                                                               : c == QLatin1String("videoEdit") || c == QLatin1String("videoExtend") ? QStringLiteral("mock-video")
                                                               : QStringLiteral("mock-") + (c == QLatin1String("image") ? QStringLiteral("image") : c)),
                                   true);
        }
        QCOMPARE(m_app->defaultModel(QStringLiteral("video")), QStringLiteral("mock:mock-video"));
        QCOMPARE(m_app->defaultModel(QStringLiteral("chat")), QStringLiteral("mock:mock-chat"));
    }

    void vibeAndCharacters()
    {
        m_app->setVibeText(QStringLiteral("1940s noir, black and white"));
        QCOMPARE(m_app->vibe().value(QStringLiteral("text")).toString(), QStringLiteral("1940s noir, black and white"));

        const QString bill = m_app->addCharacter(QStringLiteral("Bill"));
        QCOMPARE(bill, QStringLiteral("bill"));
        m_app->updateCharacter(bill, {{QStringLiteral("description"), QStringLiteral("Tall, trench coat, fedora")},
                                      {QStringLiteral("voice"), QVariantMap{{QStringLiteral("model"), QStringLiteral("mock:mock-voice")}, {QStringLiteral("id"), QStringLiteral("low")}}}});
        const auto preview = m_app->composeCharacterSheet(bill);
        QVERIFY(preview.value(QStringLiteral("text")).toString().contains(QLatin1String("Tall, trench coat")));

        QCOMPARE(waitJob(m_app->generateCharacterSheet(bill)), Job::Status::Succeeded);
        const auto c = m_app->project()->character(bill);
        const QString sheet = c.value(QStringLiteral("sheet")).toString();
        QVERIFY2(sheet.startsWith(QLatin1String("characters/bill/history/")), qPrintable(sheet));
        QVERIFY(QFileInfo::exists(m_app->project()->abs(sheet)));
        QCOMPARE(c.value(QStringLiteral("history")).toArray().size(), 1);

        const QString outfit = m_app->addOutfit(bill, QStringLiteral("Courtroom Attire"), QStringLiteral("Navy three-piece suit"));
        QCOMPARE(waitJob(m_app->generateOutfitSheet(bill, outfit)), Job::Status::Succeeded);
        const QString osheet = m_app->project()->outfit(bill, outfit).value(QStringLiteral("sheet")).toString();
        QVERIFY(osheet.startsWith(QLatin1String("characters/bill/outfits/courtroom-attire/history/")));

        // Outfit generation without a base sheet is refused up front.
        const QString ann = m_app->addCharacter(QStringLiteral("Ann"));
        m_app->addOutfit(ann, QStringLiteral("Snow"), QStringLiteral("Parka"));
        QVERIFY(m_app->generateOutfitSheet(ann, QStringLiteral("snow")).isEmpty());
    }

    void locations()
    {
        const QString loc = m_app->addLocation(QStringLiteral("Courthouse"));
        m_app->updateLocation(loc, {{QStringLiteral("description"), QStringLiteral("Marble hall, tall windows")}});
        QCOMPARE(waitJob(m_app->generateLocationImage(loc)), Job::Status::Succeeded);
        QCOMPARE(m_app->project()->location(loc).value(QStringLiteral("refs")).toArray().size(), 1);
    }

    void durationsFitTheModel()
    {
        // mock-video makes 4, 6 or 8 s clips: requests round up, and past the longest stay there.
        const QString mock = QStringLiteral("mock:mock-video");
        QCOMPARE(m_app->maxDuration(mock), 8);
        QCOMPARE(m_app->fitDuration(mock, 1), 4);
        QCOMPARE(m_app->fitDuration(mock, 5), 6);
        QCOMPARE(m_app->fitDuration(mock, 6), 6);
        QCOMPARE(m_app->fitDuration(mock, 12), 8);
        QCOMPARE(m_app->maxDuration(QStringLiteral("nobody:unknown")), 15);
        QCOMPARE(m_app->fitDuration(QStringLiteral("nobody:unknown"), 3), 3);
    }

    void sceneTakesAndGraybox()
    {
        const QString scene = m_app->addScene(QStringLiteral("Opening"));
        m_app->updateScene(scene, {{QStringLiteral("description"), QStringLiteral("@Bill:courtroom slams a folder on the table.")},
                                   {QStringLiteral("location"), QStringLiteral("courthouse")},
                                   {QStringLiteral("params"), QVariantMap{{QStringLiteral("duration"), 2}}}});
        const auto cast = m_app->resolveCast(scene);
        QCOMPARE(cast.size(), 1);
        QCOMPARE(cast[0].toMap().value(QStringLiteral("outfit")).toString(), QStringLiteral("courtroom-attire"));

        const auto bundle = m_app->composeScene(scene);
        QCOMPARE(bundle.value(QStringLiteral("refs")).toList().size(), 2); // outfit sheet + location
        QVERIFY(bundle.value(QStringLiteral("text")).toString().contains(QLatin1String("SCENE:")));

        if (!MediaService::available())
            QSKIP("ffmpeg not installed: skipping video steps");

        QCOMPARE(waitJob(m_app->generateTake(scene)), Job::Status::Succeeded);
        auto s = m_app->project()->scene(scene);
        QCOMPARE(s.value(QStringLiteral("takes")).toArray().size(), 1);
        const auto take = s.value(QStringLiteral("takes")).toArray().first().toObject();
        QCOMPARE(take.value(QStringLiteral("model")).toString(), QStringLiteral("mock-video"));
        QVERIFY(take.value(QStringLiteral("prompt")).toObject().value(QStringLiteral("text")).toString().contains(QLatin1String("VIBE:")));
        QVERIFY(take.value(QStringLiteral("duration")).toDouble() > 1.5);
        QCOMPARE(s.value(QStringLiteral("selectedTake")).toString(), QStringLiteral("take-001"));

        // Graybox edit: add a cover box, render, send to the (mock) edit model.
        const QString edit = m_app->createEdit(scene, QStringLiteral("take-001"));
        QVariantList tracks = m_app->grayboxAddTrack({}, QStringLiteral("cover"), 0);
        tracks = m_app->grayboxSetKey(tracks, tracks[0].toMap().value(QStringLiteral("id")).toString(), 1.5, 0.5, 0.5, 0.3, 0.3);
        QCOMPARE(m_app->grayboxBoxesAt(tracks, 0.75).size(), 1);
        m_app->updateEdit(scene, edit, {{QStringLiteral("tracks"), tracks}, {QStringLiteral("instruction"), QStringLiteral("Remove the folder")}});
        QSignalSpy started(m_app->jobQueue(), &JobQueue::jobsChanged);
        m_app->renderEdit(scene, edit, true);
        QTRY_VERIFY_WITH_TIMEOUT(m_app->busyEdits().isEmpty(), 60000);
        const QString rendered = m_app->project()->edit(scene, edit).value(QStringLiteral("rendered")).toString();
        QVERIFY(QFileInfo::exists(m_app->project()->abs(rendered)));
        QTRY_VERIFY_WITH_TIMEOUT(m_app->project()->takes(scene).size() == 2, 60000);
        const auto edited = m_app->project()->take(scene, QStringLiteral("take-002"));
        QCOMPARE(edited.value(QStringLiteral("edit")).toString(), edit);
        QCOMPARE(edited.value(QStringLiteral("parentTake")).toString(), QStringLiteral("take-001"));
        QCOMPARE(edited.value(QStringLiteral("capability")).toString(), QStringLiteral("videoEdit"));

        // Section edit: only [0.5, 1.5] of take-001 is grayboxed and sent; the result waits on the
        // edit for review, and approving stitches it back into a new take of the full length.
        const double fullLength = m_app->project()->take(scene, QStringLiteral("take-001")).value(QStringLiteral("duration")).toDouble();
        const QString sectionEdit = m_app->createEdit(scene, QStringLiteral("take-001"));
        m_app->updateEdit(scene, sectionEdit, {{QStringLiteral("tracks"), tracks}, {QStringLiteral("instruction"), QStringLiteral("Remove the folder")},
                                               {QStringLiteral("sectionIn"), 0.5}, {QStringLiteral("sectionOut"), 1.5}});
        m_app->renderEdit(scene, sectionEdit, true);
        QTRY_VERIFY_WITH_TIMEOUT(m_app->busyEdits().isEmpty(), 60000);
        const QString masked = m_app->project()->abs(m_app->project()->edit(scene, sectionEdit).value(QStringLiteral("rendered")).toString());
        QVERIFY(qAbs(m_app->media()->probe(masked).duration - 1.0) < 0.15);
        QTRY_VERIFY_WITH_TIMEOUT(m_app->project()->edit(scene, sectionEdit).contains(QStringLiteral("result")), 60000);
        QCOMPARE(m_app->project()->takes(scene).size(), 2); // not a take until approved
        const auto result = m_app->project()->edit(scene, sectionEdit).value(QStringLiteral("result")).toObject();
        QCOMPARE(result.value(QStringLiteral("in")).toDouble(), 0.5);
        QCOMPARE(result.value(QStringLiteral("out")).toDouble(), 1.5);

        m_app->approveEdit(scene, sectionEdit);
        QTRY_VERIFY_WITH_TIMEOUT(m_app->project()->takes(scene).size() == 3, 60000);
        QTRY_VERIFY_WITH_TIMEOUT(m_app->busyEdits().isEmpty(), 60000);
        const auto stitched = m_app->project()->take(scene, QStringLiteral("take-003"));
        QCOMPARE(stitched.value(QStringLiteral("parentTake")).toString(), QStringLiteral("take-001"));
        QCOMPARE(stitched.value(QStringLiteral("edit")).toString(), sectionEdit);
        QVERIFY2(qAbs(stitched.value(QStringLiteral("duration")).toDouble() - fullLength) < 0.2,
                 qPrintable(QStringLiteral("%1 vs %2").arg(stitched.value(QStringLiteral("duration")).toDouble()).arg(fullLength)));
        QCOMPARE(m_app->project()->scene(scene).value(QStringLiteral("selectedTake")).toString(), QStringLiteral("take-003"));
        QCOMPARE(m_app->project()->edit(scene, sectionEdit).value(QStringLiteral("approvedTake")).toString(), QStringLiteral("take-003"));
        m_app->selectTake(scene, QStringLiteral("take-002")); // as the whole-take edit left it, for later tests
    }

    void voiceAndExport()
    {
        if (!MediaService::available())
            QSKIP("ffmpeg not installed");
        const QString scene = QStringLiteral("opening");
        m_app->updateScene(scene, {{QStringLiteral("dialogue"), QVariantList{QVariantMap{{QStringLiteral("character"), QStringLiteral("bill")},
                                                                                           {QStringLiteral("line"), QStringLiteral("Order in the court")},
                                                                                           {QStringLiteral("offset"), 0.5}}}}});
        QCOMPARE(waitJob(m_app->generateVoiceLine(scene, 0)), Job::Status::Succeeded);
        const auto line = m_app->project()->scene(scene).value(QStringLiteral("dialogue")).toArray().first().toObject();
        QVERIFY(line.value(QStringLiteral("audio")).toString().startsWith(QLatin1String("audio/voice/")));

        const auto timeline = m_app->timeline();
        QCOMPARE(timeline.size(), 1);
        QVERIFY(timeline[0].toMap().value(QStringLiteral("length")).toDouble() > 1.5);
        QCOMPARE(timeline[0].toMap().value(QStringLiteral("voice")).toList().size(), 1);

        const QString out = m_tmp.filePath(QStringLiteral("film.mp4"));
        m_app->exportTimeline(out);
        QVERIFY(m_app->exporting());
        QTRY_VERIFY_WITH_TIMEOUT(!m_app->exporting(), 60000);
        const auto info = m_app->media()->probe(out);
        QVERIFY(info.ok && info.hasAudio && info.duration > 1.5);
    }

    void cutExtendFramesUndo()
    {
        if (!MediaService::available())
            QSKIP("ffmpeg not installed");
        const QString scene = QStringLiteral("opening");
        auto ids = [&] {
            QStringList out;
            for (const auto &c : m_app->sceneClips(scene))
                out << c.toMap().value(QStringLiteral("take")).toString() + QLatin1Char('@') + QString::number(c.toMap().value(QStringLiteral("in")).toDouble(), 'f', 1);
            return out;
        };
        QCOMPARE(m_app->sceneClips(scene).size(), 1); // implicit: the selected take

        // Build a cut: add a take, split it, reorder, trim.
        QVERIFY(!m_app->addClip(scene, QStringLiteral("take-001")).isEmpty());
        QCOMPARE(m_app->sceneClips(scene).size(), 2);
        const QString second = m_app->sceneClips(scene)[1].toMap().value(QStringLiteral("id")).toString();
        m_app->splitClip(scene, second, 1.0);
        QCOMPARE(ids(), (QStringList{QStringLiteral("take-002@0.0"), QStringLiteral("take-001@0.0"), QStringLiteral("take-001@1.0")}));
        const QString last = m_app->sceneClips(scene)[2].toMap().value(QStringLiteral("id")).toString();
        m_app->moveClip(scene, last, 0);
        QCOMPARE(ids().first(), QStringLiteral("take-001@1.0"));
        m_app->trimClip(scene, last, 1.2, 1.8);
        QCOMPARE(m_app->sceneClips(scene).first().toMap().value(QStringLiteral("length")).toDouble(), 0.6);
        m_app->project()->endStep();

        // Undo/redo walk through those steps.
        QVERIFY(m_app->canUndo());
        m_app->undo(); // trim
        QCOMPARE(ids().first(), QStringLiteral("take-001@1.0"));
        QVERIFY(m_app->sceneClips(scene).first().toMap().value(QStringLiteral("length")).toDouble() > 0.6);
        m_app->undo(); // move
        QCOMPARE(ids().first(), QStringLiteral("take-002@0.0"));
        m_app->undo(); // split
        QCOMPARE(m_app->sceneClips(scene).size(), 2);
        m_app->redo();
        QCOMPARE(m_app->sceneClips(scene).size(), 3);

        // Extend: the continuation lands right after the extended clip.
        QCOMPARE(waitJob(m_app->extendTake(scene, QStringLiteral("take-001"), QStringLiteral("He walks out."), 2)), Job::Status::Succeeded);
        QCoreApplication::processEvents();
        const auto clips = ids();
        QCOMPARE(clips.size(), 4);
        QCOMPARE(clips.at(3).section(QLatin1Char('@'), 0, 0), m_app->project()->takes(scene).last().value(QStringLiteral("id")).toString());
        QCOMPARE(m_app->project()->takes(scene).last().value(QStringLiteral("extends")).toString(), QStringLiteral("take-001"));

        // First/last frame control reaches the provider.
        const QString first = m_app->grabFrame(scene, QStringLiteral("take-001"), 0.5);
        QVERIFY(QFileInfo::exists(m_app->project()->abs(first)));
        m_app->setSceneFrame(scene, QStringLiteral("first"), first);
        m_app->setSceneFrame(scene, QStringLiteral("last"), first);
        const auto bundle = m_app->composeScene(scene);
        QVERIFY(bundle.value(QStringLiteral("text")).toString().contains(QLatin1String("FRAMES:")));
        const QString jobId = m_app->generateTake(scene);
        QCOMPARE(waitJob(jobId), Job::Status::Succeeded);
        const auto result = m_app->jobQueue()->job(jobId)->result();
        QVERIFY(result.value(QStringLiteral("firstFrame")).toString().endsWith(QLatin1String(".png")));
        QVERIFY(!result.value(QStringLiteral("lastFrame")).toString().isEmpty());

        // Export every clip as its own file.
        const QString dir = m_tmp.filePath(QStringLiteral("clips"));
        m_app->exportClips(dir);
        QTRY_VERIFY_WITH_TIMEOUT(!m_app->exporting(), 60000);
        QCOMPARE(QDir(dir).entryList({QStringLiteral("*.mp4")}).size(), int(m_app->sceneClips(scene).size()));
    }

    void chatTools()
    {
        // Safe tools run immediately.
        m_app->chatSend(QStringLiteral("/tool create_character {\"name\":\"Mary Jane\",\"description\":\"Red coat\"}"));
        QTRY_VERIFY_WITH_TIMEOUT(!m_app->project()->character(QStringLiteral("mary-jane")).isEmpty(), 5000);
        QTRY_VERIFY_WITH_TIMEOUT(!m_app->chatBusy(), 5000);

        // Paid tools wait for confirmation.
        m_app->chatSend(QStringLiteral("/tool generate_location_image {\"location\":\"Courthouse\"}"));
        QTRY_COMPARE_WITH_TIMEOUT(m_app->chatPending().size(), 1, 5000);
        const int before = m_app->jobQueue()->jobs().size();
        m_app->chatConfirm(m_app->chatPending().first().toMap().value(QStringLiteral("id")).toString(), true);
        QCOMPARE(m_app->jobQueue()->jobs().size(), before + 1);
        QCOMPARE(waitJob(m_app->jobQueue()->jobs().first()->id), Job::Status::Succeeded);

        // Declining records a tool result without running anything.
        m_app->chatSend(QStringLiteral("/tool generate_take {\"scene\":\"opening\"}"));
        QTRY_COMPARE_WITH_TIMEOUT(m_app->chatPending().size(), 1, 5000);
        const int jobs = m_app->jobQueue()->jobs().size();
        m_app->chatConfirm(m_app->chatPending().first().toMap().value(QStringLiteral("id")).toString(), false);
        QCOMPARE(m_app->jobQueue()->jobs().size(), jobs);

        // Direct tool calls with names instead of ids.
        const auto r = m_app->runTool(QStringLiteral("create_scene"),
                                      {{QStringLiteral("title"), QStringLiteral("Verdict")},
                                       {QStringLiteral("description"), QStringLiteral("Mary Jane reads the verdict.")},
                                       {QStringLiteral("location"), QStringLiteral("Courthouse")},
                                       {QStringLiteral("cast"), QJsonArray{QJsonObject{{QStringLiteral("character"), QStringLiteral("Bill")}, {QStringLiteral("outfit"), QStringLiteral("courtroom")}}}}});
        QVERIFY(r.value(QStringLiteral("ok")).toBool());
        const auto verdict = m_app->project()->scene(QStringLiteral("verdict"));
        QCOMPARE(verdict.value(QStringLiteral("location")).toString(), QStringLiteral("courthouse"));
        QCOMPARE(verdict.value(QStringLiteral("cast")).toArray().first().toObject().value(QStringLiteral("outfit")).toString(), QStringLiteral("courtroom-attire"));
        const auto proj = m_app->runTool(QStringLiteral("get_project"), {});
        QCOMPARE(proj.value(QStringLiteral("characters")).toArray().size(), 3);
        QVERIFY(!m_app->runTool(QStringLiteral("nope"), {}).value(QStringLiteral("ok")).toBool());
        QVERIFY(m_app->chatMessages().size() >= 6);
    }

    void reopenKeepsEverything()
    {
        const int jobs = m_app->jobQueue()->jobs().size();
        m_app->closeProject();
        QVERIFY(!m_app->projectOpen());
        m_app.reset();
        Director again(m_tmp.filePath(QStringLiteral("config")));
        QVERIFY(again.openProject(m_root));
        QCOMPARE(again.characters().size(), 3);
        QCOMPARE(again.jobQueue()->jobs().size(), jobs);
        QVERIFY(again.chatMessages().size() >= 6);
        const auto recent = again.recentProjects();
        QVERIFY(!recent.isEmpty());
        QCOMPARE(recent.first().toMap().value(QStringLiteral("path")).toString(), QDir(m_root).absolutePath()); // most recent first
        QVERIFY(!recent.first().toMap().value(QStringLiteral("name")).toString().isEmpty());
    }

    // New projects get their own folder inside the chosen location; the newest is first in recents.
    void newProjectCreatesFolder()
    {
        Director app(m_tmp.filePath(QStringLiteral("config2")));
        const QString parent = m_tmp.filePath(QStringLiteral("Films"));
        QVERIFY(app.newProject(parent, QStringLiteral("Big: Night?")));
        const QString first = QDir(parent).filePath(QStringLiteral("Big Night"));
        QCOMPARE(QDir::cleanPath(app.projectPath()), first);
        QCOMPARE(app.projectName(), QStringLiteral("Big: Night?"));
        app.setProjectName(QStringLiteral("  Long Night "));
        QCOMPARE(app.projectName(), QStringLiteral("Long Night"));
        QCOMPARE(app.recentProjects().value(0).toMap().value(QStringLiteral("name")).toString(), QStringLiteral("Long Night"));
        app.undo();
        QCOMPARE(app.projectName(), QStringLiteral("Big: Night?"));
        app.closeProject();
        QVERIFY(app.newProject(QUrl::fromLocalFile(parent).toString(), QStringLiteral("Big: Night?")));
        QCOMPARE(QDir::cleanPath(app.projectPath()), QDir(parent).filePath(QStringLiteral("Big Night 2")));
        QCOMPARE(app.projectsLocation(), QDir::cleanPath(parent));
        const auto recent = app.recentProjects();
        QCOMPARE(recent.value(0).toMap().value(QStringLiteral("path")).toString(), QDir(parent).filePath(QStringLiteral("Big Night 2")));
        QCOMPARE(recent.value(1).toMap().value(QStringLiteral("path")).toString(), first);
    }
};

QTEST_MAIN(TestWorkflow)
#include "tst_workflow.moc"

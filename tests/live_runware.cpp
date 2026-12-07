// SPDX-License-Identifier: MIT
// Runs real generations through RunwareProvider. Not part of ctest: it costs money.
//
//   live_runware <outdir> [image] [edit] [voice] [video] [extend]
//
// Uses the Runware key saved in the app (system keychain), or RUNWARE_API_KEY.
//
// With no steps it runs image, edit and voice. "video" makes a short clip whose first frame is the
// generated image; "extend" continues that clip.
#include "jobs/job.h"
#include "providers/runwareprovider.h"
#include "secrets/secretstore.h"

#include <QCoreApplication>
#include <QDir>
#include <QEventLoop>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QNetworkAccessManager>
#include <QTextStream>
#include <QTimer>

using namespace director;

namespace {
QTextStream out(stdout);

QString run(RunwareProvider &p, const QString &dir, const QString &name, const QString &model, const QJsonObject &request,
            int timeoutSec)
{
    Job job;
    job.id = name;
    job.provider = p.id();
    job.model = model;
    job.request = request;
    job.outputDir = dir;
    QJsonObject logged = request;
    logged.remove(QStringLiteral("refs"));
    out << "\n== " << name << " (" << model << ")\n" << QJsonDocument(logged).toJson(QJsonDocument::Compact) << "\n";
    out.flush();

    QString lastMsg;
    QObject::connect(&job, &Job::changed, [&] {
        if (job.message() != lastMsg) {
            lastMsg = job.message();
            out << "   " << lastMsg << "\n";
            out.flush();
        }
    });
    QEventLoop loop;
    QObject::connect(&job, &Job::finished, &loop, &QEventLoop::quit);
    QTimer::singleShot(timeoutSec * 1000, &loop, [&] {
        out << "   TIMEOUT\n";
        job.cancel();
        loop.quit();
    });
    p.start(&job);
    if (job.status() == Job::Status::Running || job.status() == Job::Status::Queued)
        loop.exec();

    if (job.status() != Job::Status::Succeeded) {
        out << "   FAILED: " << job.error() << "\n";
        return {};
    }
    const QString file = job.outputs().value(0);
    out << "   OK " << file << " (" << QFileInfo(file).size() << " bytes) result="
        << QJsonDocument(job.result()).toJson(QJsonDocument::Compact) << "\n";
    return file;
}
} // namespace

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    QStringList args = app.arguments().mid(1);
    if (args.isEmpty()) {
        out << "usage: live_runware <outdir> [image] [edit] [voice] [video] [extend]\n";
        return 2;
    }
    const QString dir = QDir(args.takeFirst()).absolutePath();
    QDir().mkpath(dir);
    if (args.isEmpty())
        args = {QStringLiteral("image"), QStringLiteral("edit"), QStringLiteral("voice")};

    QNetworkAccessManager nam;
    SecretStore secrets;
    RunwareProvider p(&nam, &secrets);
    {
        // Also use a key saved in the app (system keychain).
        QEventLoop wait;
        QObject::connect(&secrets, &SecretStore::loaded, &wait, &QEventLoop::quit);
        secrets.load({p.keyName()});
        wait.exec();
    }
    if (secrets.get(p.keyName()).isEmpty()) {
        out << "Save a Runware key in Preferences or set RUNWARE_API_KEY.\n";
        return 2;
    }

    int failures = 0;
    QString image, video;
    auto need = [&](const QString &s) { return args.contains(s); };

    if (need(QStringLiteral("image")) || need(QStringLiteral("edit")) || need(QStringLiteral("video"))) {
        image = run(p, dir, QStringLiteral("image"), QStringLiteral("google:4@3"),
                    {{QStringLiteral("capability"), QStringLiteral("image")},
                     {QStringLiteral("prompt"), QStringLiteral("A lighthouse keeper in a yellow raincoat standing on a rocky shore at dusk, cinematic")},
                     {QStringLiteral("params"), QJsonObject{{QStringLiteral("aspectRatio"), QStringLiteral("16:9")}}}},
                    180);
        failures += image.isEmpty();
    }
    if (need(QStringLiteral("edit")) && !image.isEmpty()) {
        failures += run(p, dir, QStringLiteral("edit"), QStringLiteral("google:4@3"),
                        {{QStringLiteral("capability"), QStringLiteral("imageEdit")},
                         {QStringLiteral("prompt"), QStringLiteral("The same person and scene, but the raincoat is red. Reference image 1 is the original.")},
                         {QStringLiteral("refs"), QJsonArray{image}},
                         {QStringLiteral("params"), QJsonObject{{QStringLiteral("aspectRatio"), QStringLiteral("16:9")}}}},
                        180)
                        .isEmpty();
    }
    if (need(QStringLiteral("voice"))) {
        failures += run(p, dir, QStringLiteral("voice"), QStringLiteral("minimax:speech@2.8"),
                        {{QStringLiteral("capability"), QStringLiteral("voice")},
                         {QStringLiteral("params"), QJsonObject{{QStringLiteral("text"), QStringLiteral("The light has to stay on tonight. No matter what.")}}}},
                        120)
                        .isEmpty();
    }
    if (need(QStringLiteral("video")) && !image.isEmpty()) {
        video = run(p, dir, QStringLiteral("video"), QStringLiteral("google:3@3"),
                    {{QStringLiteral("capability"), QStringLiteral("video")},
                     {QStringLiteral("prompt"), QStringLiteral("The lighthouse keeper turns and walks toward the lighthouse as waves crash.")},
                     {QStringLiteral("params"), QJsonObject{{QStringLiteral("aspectRatio"), QStringLiteral("16:9")},
                                                            {QStringLiteral("duration"), 4},
                                                            {QStringLiteral("firstFrame"), image}}}},
                    900);
        failures += video.isEmpty();
    }
    if (need(QStringLiteral("extend")) && !video.isEmpty()) {
        failures += run(p, dir, QStringLiteral("extend"), QStringLiteral("google:3@3"),
                        {{QStringLiteral("capability"), QStringLiteral("videoExtend")},
                         {QStringLiteral("prompt"), QStringLiteral("He opens the lighthouse door and steps inside.")},
                         {QStringLiteral("refVideo"), video},
                         {QStringLiteral("params"), QJsonObject{{QStringLiteral("aspectRatio"), QStringLiteral("16:9")}}}},
                        900)
                        .isEmpty();
    }
    out << "\n" << (failures ? QStringLiteral("%1 step(s) failed").arg(failures) : QStringLiteral("all steps passed")) << "\n";
    return failures ? 1 : 0;
}

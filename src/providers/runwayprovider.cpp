// SPDX-License-Identifier: MIT
#include "runwayprovider.h"

#include "../jobs/job.h"

#include <QFileInfo>
#include <QNetworkReply>
#include <QRegularExpression>

namespace director {

namespace {
const QString kBase = QStringLiteral("https://api.dev.runwayml.com/v1");
constexpr qint64 kMaxInline = 16 * 1024 * 1024; // data URIs above this are refused by most APIs
}

QString RunwayProvider::description() const
{
    return tr("Aleph video-to-video editing (good for graybox edits) and Act-Two, which drives a "
              "character with a video of your own performance.");
}

net::Headers RunwayProvider::headers() const
{
    return {{"Authorization", "Bearer " + apiKey().toUtf8()}, {"X-Runway-Version", "2024-11-06"}};
}

QList<ModelInfo> RunwayProvider::builtInModels() const
{
    return {
        ModelInfo{id(), QStringLiteral("aleph2"), QStringLiteral("Aleph 2 (video to video)"), {Cap::VideoEdit}, 1, true, {}, {}, {}},
        ModelInfo{id(), QStringLiteral("act_two"), QStringLiteral("Act-Two (character performance)"), {Cap::MotionRef}, 1, true, {}, {},
                  QStringLiteral("Uses the first character's sheet and the scene's performance video (3-30 s).")},
    };
}

void RunwayProvider::start(Job *job)
{
    if (failIfNoKey(job))
        return;
    const QString cap = job->capability();
    const QString video = job->refVideo();
    if (video.isEmpty()) {
        job->fail(tr("Runway models need an input video (a graybox edit or a performance)."));
        return;
    }
    if (QFileInfo(video).size() > kMaxInline) {
        job->fail(tr("The input video is too large to send inline (over 16 MB). Trim it first."));
        return;
    }
    QJsonObject body;
    QString endpoint;
    QString prompt = job->prompt();
    if (prompt.size() > 1000)
        prompt = prompt.left(997) + QStringLiteral("...");
    if (cap == Cap::VideoEdit) {
        endpoint = QStringLiteral("/video_to_video");
        body = {{QStringLiteral("model"), job->model},
                {QStringLiteral("videoUri"), net::dataUri(video)},
                {QStringLiteral("promptText"), prompt}};
        QJsonArray refs;
        for (const QString &r : job->refs().mid(0, 1))
            refs.append(QJsonObject{{QStringLiteral("type"), QStringLiteral("image")}, {QStringLiteral("uri"), net::dataUri(r)}});
        if (!refs.isEmpty())
            body.insert(QStringLiteral("references"), refs);
    } else if (cap == Cap::MotionRef) {
        const QStringList refs = job->refs();
        if (refs.isEmpty()) {
            job->fail(tr("Act-Two needs a character image: give the character a sheet first."));
            return;
        }
        endpoint = QStringLiteral("/character_performance");
        body = {{QStringLiteral("model"), job->model},
                {QStringLiteral("character"), QJsonObject{{QStringLiteral("type"), QStringLiteral("image")}, {QStringLiteral("uri"), net::dataUri(refs.first())}}},
                {QStringLiteral("reference"), QJsonObject{{QStringLiteral("type"), QStringLiteral("video")}, {QStringLiteral("uri"), net::dataUri(video)}}}};
    } else {
        job->fail(tr("Runway cannot do \"%1\" in Genesis Studio yet.").arg(cap));
        return;
    }
    job->setProgress(-1, tr("Uploading to Runway…"));
    net::onFinished(postJson(QUrl(kBase + endpoint), headers(), body, 600000), job, [this, job](const net::Response &r) {
        if (!r.ok()) {
            job->fail(r.errorMessage());
            return;
        }
        const QString taskId = r.json().value(QStringLiteral("id")).toString();
        if (taskId.isEmpty()) {
            job->fail(tr("Runway did not return a task id."));
            return;
        }
        job->setState({{QStringLiteral("taskId"), taskId}});
        later(job, 5000, [this, job] { poll(job); });
    });
}

void RunwayProvider::resume(Job *job)
{
    static const QRegularExpression safe(QStringLiteral("^[A-Za-z0-9_\\-]+$"));
    if (!safe.match(job->state.value(QStringLiteral("taskId")).toString()).hasMatch()) {
        Provider::resume(job);
        return;
    }
    if (job->state.value(QStringLiteral("taskId")).toString().isEmpty())
        Provider::resume(job);
    else
        poll(job);
}

void RunwayProvider::poll(Job *job)
{
    const QUrl url(kBase + QStringLiteral("/tasks/") + job->state.value(QStringLiteral("taskId")).toString());
    net::onFinished(getReq(url, headers()), job, [this, job](const net::Response &r) {
        if (!r.ok()) {
            if (r.status == 0 || r.status >= 500 || r.status == 429) {
                later(job, 10000, [this, job] { poll(job); });
                return;
            }
            job->fail(r.errorMessage());
            return;
        }
        const auto j = r.json();
        const QString status = j.value(QStringLiteral("status")).toString();
        if (status == QLatin1String("SUCCEEDED")) {
            const QString out = j.value(QStringLiteral("output")).toArray().at(0).toString();
            if (out.isEmpty()) {
                job->fail(tr("Runway finished without an output."));
                return;
            }
            download(job, QUrl(out), {}, QStringLiteral("mp4"), [job](const QString &p) { job->succeed({p}); });
            return;
        }
        if (status == QLatin1String("FAILED") || status == QLatin1String("CANCELLED")) {
            job->fail(tr("Runway task %1: %2").arg(status.toLower(), j.value(QStringLiteral("failure")).toString()));
            return;
        }
        job->setProgress(j.value(QStringLiteral("progress")).toDouble(-1), tr("Runway: %1").arg(status.toLower()));
        later(job, 5000, [this, job] { poll(job); });
    });
}

// Balance: the organization's credits (1 credit = $0.01).
void RunwayProvider::fetchBalance(BalanceCallback done)
{
    net::onFinished(getReq(QUrl(kBase + QStringLiteral("/organization")), headers(), 30000), this, [done](const net::Response &r) {
        const auto o = r.json();
        if (!r.ok() || !o.contains(QStringLiteral("creditBalance"))) {
            done({{QStringLiteral("error"), r.errorMessage()}});
            return;
        }
        const qint64 credits = o.value(QStringLiteral("creditBalance")).toInteger();
        done({{QStringLiteral("text"), tr("%L1 credits").arg(credits)},
              {QStringLiteral("amount"), double(credits)},
              {QStringLiteral("low"), credits < 200},
              {QStringLiteral("detail"), tr("about $%1").arg(credits / 100.0, 0, 'f', 2)}});
    });
}

} // namespace director

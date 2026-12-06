// SPDX-License-Identifier: MIT
#include "runwareprovider.h"

#include "../jobs/job.h"

#include <QJsonDocument>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QRegularExpression>
#include <QSize>
#include <QUuid>

namespace director {

namespace {
const QString kUrl = QStringLiteral("https://api.runware.ai/v1");

QSize imageSize(const QString &ar)
{
    if (ar == QLatin1String("9:16")) return {768, 1344};
    if (ar == QLatin1String("1:1")) return {1024, 1024};
    if (ar == QLatin1String("4:3")) return {1152, 896};
    if (ar == QLatin1String("3:4")) return {896, 1152};
    return {1344, 768};
}

QSize videoSize(const QString &ar, const QString &resolution)
{
    const bool hd = resolution == QLatin1String("1080p");
    if (ar == QLatin1String("9:16")) return hd ? QSize(1080, 1920) : QSize(720, 1280);
    if (ar == QLatin1String("1:1")) return hd ? QSize(1080, 1080) : QSize(720, 720);
    return hd ? QSize(1920, 1080) : QSize(1280, 720);
}
} // namespace

QString RunwareProvider::description() const
{
    return tr("Fast, low-cost access to many image, video and speech models (Nano Banana, Seedream, "
              "Veo, Seedance, Kling, MiniMax…) with one key. Supports first/last frames and extending clips.");
}

net::Headers RunwareProvider::headers() const
{
    return {{"Authorization", "Bearer " + apiKey().toUtf8()}};
}

QList<ModelInfo> RunwareProvider::builtInModels() const
{
    const QStringList imgAr{QStringLiteral("16:9"), QStringLiteral("1:1"), QStringLiteral("9:16"), QStringLiteral("4:3"), QStringLiteral("3:4")};
    const QStringList vidAr{QStringLiteral("16:9"), QStringLiteral("9:16")};
    return {
        ModelInfo{id(), QStringLiteral("google:4@3"), QStringLiteral("Nano Banana 2"), {Cap::Image, Cap::ImageEdit}, 14, false, imgAr, {}, {}},
        ModelInfo{id(), QStringLiteral("google:4@2"), QStringLiteral("Nano Banana Pro"), {Cap::Image, Cap::ImageEdit}, 14, false, imgAr, {}, {}},
        ModelInfo{id(), QStringLiteral("bytedance:seedream@4.5"), QStringLiteral("Seedream 4.5"), {Cap::Image, Cap::ImageEdit}, 10, false, imgAr, {}, {}},
        ModelInfo{id(), QStringLiteral("bfl:5@1"), QStringLiteral("FLUX.2 [pro]"), {Cap::Image, Cap::ImageEdit}, 8, false, imgAr, {}, {}},
        ModelInfo{id(), QStringLiteral("google:3@2"), QStringLiteral("Veo 3.1"), {Cap::Video, Cap::VideoExtend}, 3, true, vidAr, {4, 6, 8},
                  QStringLiteral("8 s with reference images; extending adds 7 s.")}.frames(true, true),
        ModelInfo{id(), QStringLiteral("google:3@3"), QStringLiteral("Veo 3.1 Fast"), {Cap::Video, Cap::VideoExtend}, 3, true, vidAr, {4, 6, 8}, {}}.frames(true, true),
        ModelInfo{id(), QStringLiteral("bytedance:seedance@2.0"), QStringLiteral("Seedance 2.0"), {Cap::Video}, 9, false, vidAr, {4, 5, 6, 8, 10, 12, 15}, {}}.frames(true, true),
        ModelInfo{id(), QStringLiteral("klingai:kling-video@3-pro"), QStringLiteral("Kling 3 Pro"), {Cap::Video}, 4, false, vidAr, {5, 10}, {}},
        ModelInfo{id(), QStringLiteral("minimax:speech@2.8"), QStringLiteral("MiniMax Speech 2.8"), {Cap::Voice}, 0, false, {}, {}, {}},
    };
}

QJsonObject RunwareProvider::buildTask(Job *job, const QString &taskUuid) const
{
    const QString cap = job->capability();
    const auto params = job->params();
    const QString ar = params.value(QStringLiteral("aspectRatio")).toString(QStringLiteral("16:9"));
    QJsonObject task{{QStringLiteral("taskUUID"), taskUuid}, {QStringLiteral("model"), job->model}, {QStringLiteral("includeCost"), true}};

    if (cap == Cap::Voice) {
        task.insert(QStringLiteral("taskType"), QStringLiteral("audioInference"));
        task.insert(QStringLiteral("outputFormat"), QStringLiteral("MP3"));
        QJsonObject speech{{QStringLiteral("text"), params.value(QStringLiteral("text")).toString(job->prompt())}};
        const QString voice = params.value(QStringLiteral("voiceId")).toString();
        if (!voice.isEmpty())
            speech.insert(QStringLiteral("voice"), voice);
        task.insert(QStringLiteral("speech"), speech);
        return task;
    }

    QJsonObject inputs;
    QJsonArray refs;
    for (const QString &r : job->refs())
        refs.append(net::dataUri(r));

    if (cap == Cap::Image || cap == Cap::ImageEdit) {
        const QSize size = imageSize(ar);
        task.insert(QStringLiteral("taskType"), QStringLiteral("imageInference"));
        task.insert(QStringLiteral("positivePrompt"), job->prompt());
        task.insert(QStringLiteral("width"), size.width());
        task.insert(QStringLiteral("height"), size.height());
        task.insert(QStringLiteral("numberResults"), 1);
        task.insert(QStringLiteral("outputType"), QStringLiteral("URL"));
        task.insert(QStringLiteral("outputFormat"), QStringLiteral("PNG"));
        if (!refs.isEmpty())
            inputs.insert(QStringLiteral("referenceImages"), refs);
    } else {
        const QSize size = videoSize(ar, params.value(QStringLiteral("resolution")).toString());
        task.insert(QStringLiteral("taskType"), QStringLiteral("videoInference"));
        task.insert(QStringLiteral("positivePrompt"), job->prompt());
        task.insert(QStringLiteral("width"), size.width());
        task.insert(QStringLiteral("height"), size.height());
        task.insert(QStringLiteral("outputFormat"), QStringLiteral("MP4"));
        task.insert(QStringLiteral("numberResults"), 1);
        task.insert(QStringLiteral("deliveryMethod"), QStringLiteral("async"));
        if (params.contains(QStringLiteral("duration")))
            task.insert(QStringLiteral("duration"), params.value(QStringLiteral("duration")).toInt());
        QJsonArray frames;
        if (const QString f = params.value(QStringLiteral("firstFrame")).toString(); !f.isEmpty())
            frames.append(QJsonObject{{QStringLiteral("image"), net::dataUri(f)}, {QStringLiteral("frame"), QStringLiteral("first")}});
        if (const QString f = params.value(QStringLiteral("lastFrame")).toString(); !f.isEmpty())
            frames.append(QJsonObject{{QStringLiteral("image"), net::dataUri(f)}, {QStringLiteral("frame"), QStringLiteral("last")}});
        // Runware does not allow frame images and reference images together; frames win.
        if (!frames.isEmpty())
            inputs.insert(QStringLiteral("frameImages"), frames);
        else if (!refs.isEmpty())
            inputs.insert(QStringLiteral("referenceImages"), refs);
        if ((cap == Cap::VideoExtend || cap == Cap::VideoEdit) && !job->refVideo().isEmpty())
            inputs.insert(QStringLiteral("video"), net::dataUri(job->refVideo()));
        if (job->model.startsWith(QLatin1String("google:")))
            task.insert(QStringLiteral("providerSettings"), QJsonObject{{QStringLiteral("google"), QJsonObject{{QStringLiteral("generateAudio"), true}}}});
    }
    if (!inputs.isEmpty())
        task.insert(QStringLiteral("inputs"), inputs);
    return task;
}

void RunwareProvider::start(Job *job)
{
    if (failIfNoKey(job))
        return;
    const QString cap = job->capability();
    if (cap != Cap::Image && cap != Cap::ImageEdit && cap != Cap::Video && cap != Cap::VideoExtend
        && cap != Cap::VideoEdit && cap != Cap::Voice) {
        job->fail(tr("Runware cannot do \"%1\" in Director yet.").arg(cap));
        return;
    }
    const QString uuid = QUuid::createUuid().toString(QUuid::WithoutBraces);
    job->setState({{QStringLiteral("taskUUID"), uuid}});
    send(job, buildTask(job, uuid));
}

void RunwareProvider::send(Job *job, const QJsonObject &task)
{
    job->setProgress(-1, tr("Sending to Runware…"));
    auto req = net::request(QUrl(kUrl), headers(), 600000);
    req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    auto *reply = nam()->post(req, QJsonDocument(QJsonArray{task}).toJson(QJsonDocument::Compact));
    net::onFinished(reply, job, [this, job](const net::Response &r) {
        if (!r.ok() && r.json().value(QStringLiteral("errors")).toArray().isEmpty()) {
            job->fail(r.errorMessage());
            return;
        }
        if (!handle(job, r.json()))
            later(job, 4000, [this, job] { poll(job); });
    });
}

void RunwareProvider::resume(Job *job)
{
    static const QRegularExpression uuid(QStringLiteral("^[0-9a-fA-F-]{36}$"));
    if (!uuid.match(job->state.value(QStringLiteral("taskUUID")).toString()).hasMatch()) {
        Provider::resume(job);
        return;
    }
    poll(job);
}

void RunwareProvider::poll(Job *job)
{
    const QJsonObject task{{QStringLiteral("taskType"), QStringLiteral("getResponse")},
                           {QStringLiteral("taskUUID"), job->state.value(QStringLiteral("taskUUID")).toString()}};
    auto req = net::request(QUrl(kUrl), headers(), 60000);
    req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    auto *reply = nam()->post(req, QJsonDocument(QJsonArray{task}).toJson(QJsonDocument::Compact));
    net::onFinished(reply, job, [this, job](const net::Response &r) {
        if (!r.ok() && r.json().value(QStringLiteral("errors")).toArray().isEmpty()) {
            if (r.status == 0 || r.status >= 500 || r.status == 429) {
                later(job, 10000, [this, job] { poll(job); });
                return;
            }
            job->fail(r.errorMessage());
            return;
        }
        if (!handle(job, r.json()))
            later(job, 5000, [this, job] { poll(job); });
    });
}

bool RunwareProvider::handle(Job *job, const QJsonObject &response)
{
    const QString uuid = job->state.value(QStringLiteral("taskUUID")).toString();
    for (const auto &ev : response.value(QStringLiteral("errors")).toArray()) {
        const auto e = ev.toObject();
        if (e.value(QStringLiteral("taskUUID")).toString().isEmpty() || e.value(QStringLiteral("taskUUID")).toString() == uuid) {
            job->fail(tr("Runware: %1").arg(e.value(QStringLiteral("message")).toString(e.value(QStringLiteral("code")).toString())));
            return true;
        }
    }
    for (const auto &dv : response.value(QStringLiteral("data")).toArray()) {
        const auto d = dv.toObject();
        if (d.value(QStringLiteral("taskUUID")).toString() != uuid)
            continue;
        const QString status = d.value(QStringLiteral("status")).toString();
        if (status == QLatin1String("error")) {
            job->fail(tr("Runware: generation failed."));
            return true;
        }
        QString url;
        for (const char *k : {"videoURL", "imageURL", "audioURL", "mediaURL"})
            if (url.isEmpty())
                url = d.value(QLatin1String(k)).toString();
        if (!url.isEmpty()) {
            const QJsonObject result{{QStringLiteral("cost"), d.value(QStringLiteral("cost"))}};
            download(job, QUrl(url), {}, QString(), [job, result](const QString &p) { job->succeed({p}, result); });
            return true;
        }
        const double progress = d.value(QStringLiteral("progress")).toDouble(-1);
        job->setProgress(progress >= 0 ? progress / 100.0 : -1, tr("Runware: %1").arg(status.isEmpty() ? tr("processing") : status));
    }
    return false;
}

} // namespace director

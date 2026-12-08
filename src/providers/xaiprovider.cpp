// SPDX-License-Identifier: MIT
#include "xaiprovider.h"

#include "../jobs/job.h"

#include <QNetworkReply>

#include <algorithm>
#include <QRegularExpression>

namespace director {

namespace {
const QString kBase = QStringLiteral("https://api.x.ai/v1");
}

QString XaiProvider::description() const
{
    return tr("Grok chat, Grok Imagine images and Grok Imagine video, including editing an input video.");
}

net::Headers XaiProvider::headers() const
{
    return {{"Authorization", "Bearer " + apiKey().toUtf8()}};
}

QList<ModelInfo> XaiProvider::builtInModels() const
{
    const QStringList ar{QStringLiteral("16:9"), QStringLiteral("9:16"), QStringLiteral("1:1")};
    return {
        ModelInfo{id(), QStringLiteral("grok-4.7"), QStringLiteral("Grok 4.7"), {Cap::Chat}, 0, false, {}, {}, {}},
        ModelInfo{id(), QStringLiteral("grok-imagine-image-2.0"), QStringLiteral("Grok Imagine Image 2.0"), {Cap::Image, Cap::ImageEdit}, 5, false, ar, {}, {}},
        ModelInfo{id(), QStringLiteral("grok-imagine-video-1.5"), QStringLiteral("Grok Imagine Video 1.5"), {Cap::Video}, 4, false, ar, {4, 6, 8, 10, 15},
                  QStringLiteral("A first frame replaces the aspect ratio.")}.frames(true, false),
        ModelInfo{id(), QStringLiteral("grok-imagine-video"), QStringLiteral("Grok Imagine Video (edit / extend)"), {Cap::VideoEdit, Cap::VideoExtend}, 0, true, ar, {2, 4, 6, 8, 10},
                  QStringLiteral("Edits or extends an input video.")},
    };
}

ChatStream *XaiProvider::chat(const QString &model, const QJsonArray &messages, const QJsonArray &tools)
{
    QJsonObject body{{QStringLiteral("model"), model}, {QStringLiteral("messages"), messages}};
    if (!tools.isEmpty())
        body.insert(QStringLiteral("tools"), tools);
    return new OpenAIChatStream(nam(), QUrl(kBase + QStringLiteral("/chat/completions")), headers(), body, this);
}

void XaiProvider::start(Job *job)
{
    if (failIfNoKey(job))
        return;
    const QString cap = job->capability();
    if (cap == Cap::Image || cap == Cap::ImageEdit)
        startImage(job);
    else if (cap == Cap::Video || cap == Cap::VideoEdit || cap == Cap::VideoExtend)
        startVideo(job);
    else
        job->fail(tr("xAI cannot do \"%1\" in Genesis Studio yet.").arg(cap));
}

void XaiProvider::startImage(Job *job)
{
    const QStringList refs = job->refs();
    QJsonObject body{{QStringLiteral("model"), job->model},
                     {QStringLiteral("prompt"), job->prompt()},
                     {QStringLiteral("n"), 1},
                     {QStringLiteral("response_format"), QStringLiteral("b64_json")}};
    const QString ar = job->params().value(QStringLiteral("aspectRatio")).toString();
    if (!ar.isEmpty())
        body.insert(QStringLiteral("aspect_ratio"), ar);
    QString endpoint = QStringLiteral("/images/generations");
    if (!refs.isEmpty()) {
        endpoint = QStringLiteral("/images/edits");
        QJsonArray images;
        for (const QString &r : refs.mid(0, 5))
            images.append(QJsonObject{{QStringLiteral("url"), net::dataUri(r)}});
        body.insert(QStringLiteral("images"), images);
    }
    job->setProgress(-1, tr("Generating image…"));
    net::onFinished(postJson(QUrl(kBase + endpoint), headers(), body, 300000), job, [this, job](const net::Response &r) {
        if (!r.ok()) {
            job->fail(r.errorMessage());
            return;
        }
        const auto item = r.json().value(QStringLiteral("data")).toArray().at(0).toObject();
        const QString b64 = item.value(QStringLiteral("b64_json")).toString();
        if (!b64.isEmpty()) {
            const QByteArray bytes = QByteArray::fromBase64(b64.toLatin1());
            const QString ext = bytes.startsWith("\x89PNG") ? QStringLiteral("png") : QStringLiteral("jpg");
            const QString path = saveOutput(job, bytes, ext);
            path.isEmpty() ? job->fail(tr("Could not save the image.")) : job->succeed({path});
            return;
        }
        const QString url = item.value(QStringLiteral("url")).toString();
        if (url.isEmpty()) {
            job->fail(tr("xAI returned no image."));
            return;
        }
        download(job, QUrl(url), {}, QString(), [job](const QString &p) { job->succeed({p}); });
    });
}

void XaiProvider::startVideo(Job *job)
{
    const bool edit = job->capability() == Cap::VideoEdit || job->capability() == Cap::VideoExtend;
    const bool extend = job->capability() == Cap::VideoExtend;
    QJsonObject body{{QStringLiteral("model"), job->model}, {QStringLiteral("prompt"), job->prompt()}};
    const auto params = job->params();
    QString endpoint;
    if (edit) {
        endpoint = extend ? QStringLiteral("/videos/extensions") : QStringLiteral("/videos/edits");
        if (extend && params.contains(QStringLiteral("duration")))
            body.insert(QStringLiteral("duration"), std::clamp(params.value(QStringLiteral("duration")).toInt(), 2, 10));
        if (job->refVideo().isEmpty()) {
            job->fail(tr("No input video to edit."));
            return;
        }
        body.insert(QStringLiteral("video"), QJsonObject{{QStringLiteral("url"), net::dataUri(job->refVideo())}});
    } else {
        endpoint = QStringLiteral("/videos/generations");
        if (params.contains(QStringLiteral("duration")))
            body.insert(QStringLiteral("duration"), params.value(QStringLiteral("duration")).toInt());
        if (params.contains(QStringLiteral("aspectRatio")))
            body.insert(QStringLiteral("aspect_ratio"), params.value(QStringLiteral("aspectRatio")));
        body.insert(QStringLiteral("resolution"), params.value(QStringLiteral("resolution")).toString(QStringLiteral("720p")));
        QJsonArray refs;
        for (const QString &r : job->refs())
            refs.append(QJsonObject{{QStringLiteral("url"), net::dataUri(r)}});
        if (!refs.isEmpty())
            body.insert(QStringLiteral("reference_images"), refs);
        const QString first = params.value(QStringLiteral("firstFrame")).toString();
        if (!first.isEmpty())
            body.insert(QStringLiteral("image"), QJsonObject{{QStringLiteral("url"), net::dataUri(first)}});
    }
    job->setProgress(-1, tr("Submitting video job…"));
    net::onFinished(postJson(QUrl(kBase + endpoint), headers(), body), job, [this, job](const net::Response &r) {
        if (!r.ok()) {
            job->fail(r.errorMessage());
            return;
        }
        const QString rid = r.json().value(QStringLiteral("request_id")).toString();
        if (rid.isEmpty()) {
            job->fail(tr("xAI did not return a request id."));
            return;
        }
        job->setState({{QStringLiteral("requestId"), rid}});
        later(job, 5000, [this, job] { poll(job); });
    });
}

void XaiProvider::resume(Job *job)
{
    static const QRegularExpression safe(QStringLiteral("^[A-Za-z0-9_\\-]+$"));
    if (!safe.match(job->state.value(QStringLiteral("requestId")).toString()).hasMatch()) {
        Provider::resume(job);
        return;
    }
    if (job->state.value(QStringLiteral("requestId")).toString().isEmpty())
        Provider::resume(job);
    else
        poll(job);
}

void XaiProvider::poll(Job *job)
{
    const QString rid = job->state.value(QStringLiteral("requestId")).toString();
    net::onFinished(getReq(QUrl(kBase + QStringLiteral("/videos/") + rid), headers()), job, [this, job](const net::Response &r) {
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
        if (status == QLatin1String("done")) {
            const auto video = j.value(QStringLiteral("video")).toObject();
            if (video.contains(QStringLiteral("respect_moderation")) && !video.value(QStringLiteral("respect_moderation")).toBool()) {
                job->fail(tr("xAI withheld the video for moderation reasons."));
                return;
            }
            const QString url = video.value(QStringLiteral("url")).toString();
            if (url.isEmpty()) {
                job->fail(tr("Finished, but no video URL was returned."));
                return;
            }
            download(job, QUrl(url), {}, QStringLiteral("mp4"), [job](const QString &p) { job->succeed({p}); });
            return;
        }
        if (status == QLatin1String("failed") || status == QLatin1String("expired")) {
            job->fail(tr("xAI video job %1. %2").arg(status, j.value(QStringLiteral("error")).toVariant().toString()));
            return;
        }
        const double progress = j.value(QStringLiteral("progress")).toDouble(-1);
        job->setProgress(progress >= 0 ? progress / 100.0 : -1, tr("xAI: %1").arg(status));
        later(job, 5000, [this, job] { poll(job); });
    });
}

} // namespace director

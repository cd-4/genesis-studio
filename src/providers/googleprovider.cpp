// SPDX-License-Identifier: MIT
#include "googleprovider.h"

#include "../jobs/job.h"

#include <QNetworkReply>

#include <functional>

namespace director {

namespace {
const QString kBase = QStringLiteral("https://generativelanguage.googleapis.com/v1beta");

// Finds the first content block of `type` ("video"/"image") anywhere in a response.
QJsonObject findBlock(const QJsonValue &v, const QString &type)
{
    if (v.isObject()) {
        const auto o = v.toObject();
        if (o.value(QStringLiteral("type")).toString() == type
            && (o.contains(QStringLiteral("data")) || o.contains(QStringLiteral("uri"))))
            return o;
        for (auto it = o.begin(); it != o.end(); ++it) {
            const auto found = findBlock(it.value(), type);
            if (!found.isEmpty())
                return found;
        }
    } else if (v.isArray()) {
        for (const auto &x : v.toArray()) {
            const auto found = findBlock(x, type);
            if (!found.isEmpty())
                return found;
        }
    }
    return {};
}
} // namespace

QString GoogleProvider::description() const
{
    return tr("Gemini chat, Nano Banana image models (great for consistent character sheets) and "
              "Gemini Omni video, which can also edit an input video.");
}

net::Headers GoogleProvider::headers() const
{
    return {{"x-goog-api-key", apiKey().toUtf8()}};
}

QList<ModelInfo> GoogleProvider::builtInModels() const
{
    const QStringList imgAr{QStringLiteral("16:9"), QStringLiteral("1:1"), QStringLiteral("9:16"), QStringLiteral("4:3"), QStringLiteral("3:4")};
    const QStringList vidAr{QStringLiteral("16:9"), QStringLiteral("9:16")};
    return {
        ModelInfo{id(), QStringLiteral("gemini-nano-banana-2.1"), QStringLiteral("Nano Banana 2.1"), {Cap::Image, Cap::ImageEdit}, 14, false, imgAr, {}, {}},
        ModelInfo{id(), QStringLiteral("gemini-3.1-flash-image"), QStringLiteral("Nano Banana 2 (Gemini 3.1 Flash Image)"), {Cap::Image, Cap::ImageEdit}, 14, false, imgAr, {}, {}},
        ModelInfo{id(), QStringLiteral("gemini-3-pro-image"), QStringLiteral("Nano Banana Pro"), {Cap::Image, Cap::ImageEdit}, 14, false, imgAr, {}, {}},
        ModelInfo{id(), QStringLiteral("gemini-omni-1.2-flash"), QStringLiteral("Gemini Omni 1.2 Flash"),
                  {Cap::Video, Cap::VideoEdit, Cap::VideoExtend, Cap::MotionRef}, 6, true, vidAr, {4, 6, 8, 10, 15},
                  QStringLiteral("Edits input videos up to 15 s and extends clips (uses the last 10 s).")},
    };
}

void GoogleProvider::refreshModels()
{
    if (!ready())
        return;
    QUrl url(kBase + QStringLiteral("/models"));
    url.setQuery(QStringLiteral("pageSize=200"));
    net::onFinished(getReq(url, headers()), this, [this](const net::Response &r) {
        if (!r.ok()) {
            emit message(tr("Gemini models: %1").arg(r.errorMessage()));
            return;
        }
        QList<ModelInfo> list;
        for (const auto &v : r.json().value(QStringLiteral("models")).toArray()) {
            const auto m = v.toObject();
            QString mid = m.value(QStringLiteral("name")).toString();
            if (mid.startsWith(QLatin1String("models/")))
                mid = mid.mid(7);
            const auto methods = m.value(QStringLiteral("supportedGenerationMethods")).toArray();
            if (!methods.contains(QStringLiteral("generateContent")) || !mid.startsWith(QLatin1String("gemini")))
                continue;
            ModelInfo info;
            info.id = mid;
            info.name = m.value(QStringLiteral("displayName")).toString();
            if (mid.contains(QLatin1String("image"))) {
                info.caps = {Cap::Image, Cap::ImageEdit};
                info.maxRefImages = 14;
            } else if (mid.contains(QLatin1String("omni")) || mid.contains(QLatin1String("tts"))
                       || mid.contains(QLatin1String("embedding"))) {
                continue;
            } else {
                info.caps = {Cap::Chat};
            }
            list << info;
        }
        m_fetched = list;
        emit modelsChanged();
    });
}

ChatStream *GoogleProvider::chat(const QString &model, const QJsonArray &messages, const QJsonArray &tools)
{
    QJsonObject body{{QStringLiteral("model"), model}, {QStringLiteral("messages"), messages}};
    if (!tools.isEmpty())
        body.insert(QStringLiteral("tools"), tools);
    return new OpenAIChatStream(nam(), QUrl(kBase + QStringLiteral("/openai/chat/completions")),
                                {{"Authorization", "Bearer " + apiKey().toUtf8()}}, body, this);
}

void GoogleProvider::start(Job *job)
{
    if (failIfNoKey(job))
        return;
    const QString cap = job->capability();
    if (cap == Cap::Image || cap == Cap::ImageEdit)
        startImage(job);
    else if (cap == Cap::Video || cap == Cap::VideoEdit || cap == Cap::VideoExtend || cap == Cap::MotionRef)
        startVideo(job);
    else
        job->fail(tr("Google cannot do \"%1\" in Genesis Studio yet.").arg(cap));
}

void GoogleProvider::startImage(Job *job)
{
    QJsonArray parts{QJsonObject{{QStringLiteral("text"), job->prompt()}}};
    for (const QString &ref : job->refs())
        parts.append(QJsonObject{{QStringLiteral("inline_data"), QJsonObject{{QStringLiteral("mime_type"), net::mimeFor(ref)}, {QStringLiteral("data"), net::base64File(ref)}}}});
    QJsonObject genConfig{{QStringLiteral("responseModalities"), QJsonArray{QStringLiteral("TEXT"), QStringLiteral("IMAGE")}}};
    const QString ar = job->params().value(QStringLiteral("aspectRatio")).toString();
    QJsonObject imageConfig;
    if (!ar.isEmpty())
        imageConfig.insert(QStringLiteral("aspectRatio"), ar);
    const QString size = job->params().value(QStringLiteral("imageSize")).toString();
    if (!size.isEmpty())
        imageConfig.insert(QStringLiteral("imageSize"), size);
    if (!imageConfig.isEmpty())
        genConfig.insert(QStringLiteral("imageConfig"), imageConfig);
    const QJsonObject body{{QStringLiteral("contents"), QJsonArray{QJsonObject{{QStringLiteral("parts"), parts}}}},
                           {QStringLiteral("generationConfig"), genConfig}};
    job->setProgress(-1, tr("Generating image…"));
    const QUrl url(kBase + QStringLiteral("/models/%1:generateContent").arg(job->model));
    net::onFinished(postJson(url, headers(), body, 300000), job, [this, job](const net::Response &r) {
        if (!r.ok()) {
            job->fail(r.errorMessage());
            return;
        }
        QStringList outputs;
        QString text;
        const auto parts = r.json().value(QStringLiteral("candidates")).toArray().at(0).toObject()
                               .value(QStringLiteral("content")).toObject().value(QStringLiteral("parts")).toArray();
        for (const auto &pv : parts) {
            const auto part = pv.toObject();
            auto inline_ = part.value(QStringLiteral("inlineData")).toObject();
            if (inline_.isEmpty())
                inline_ = part.value(QStringLiteral("inline_data")).toObject();
            if (!inline_.isEmpty()) {
                QString mime = inline_.value(QStringLiteral("mimeType")).toString();
                if (mime.isEmpty())
                    mime = inline_.value(QStringLiteral("mime_type")).toString();
                const QString path = saveOutput(job, QByteArray::fromBase64(inline_.value(QStringLiteral("data")).toString().toLatin1()),
                                                net::extForMime(mime));
                if (!path.isEmpty())
                    outputs << path;
            } else {
                text += part.value(QStringLiteral("text")).toString();
            }
        }
        if (outputs.isEmpty()) {
            const QString reason = r.json().value(QStringLiteral("candidates")).toArray().at(0).toObject()
                                       .value(QStringLiteral("finishReason")).toString();
            job->fail(tr("No image returned (%1). %2").arg(reason, text.left(300)));
        } else {
            job->succeed(outputs, {{QStringLiteral("text"), text}});
        }
    });
}

void GoogleProvider::startVideo(Job *job)
{
    QJsonArray input{QJsonObject{{QStringLiteral("type"), QStringLiteral("text")}, {QStringLiteral("text"), job->prompt()}}};
    const QString video = job->refVideo();
    if (!video.isEmpty())
        input.append(QJsonObject{{QStringLiteral("type"), QStringLiteral("video")},
                                 {QStringLiteral("mime_type"), net::mimeFor(video)},
                                 {QStringLiteral("data"), net::base64File(video)}});
    for (const QString &ref : job->refs())
        input.append(QJsonObject{{QStringLiteral("type"), QStringLiteral("image")},
                                 {QStringLiteral("mime_type"), net::mimeFor(ref)},
                                 {QStringLiteral("data"), net::base64File(ref)}});
    QJsonObject format{{QStringLiteral("type"), QStringLiteral("video")}};
    const auto params = job->params();
    if (params.contains(QStringLiteral("aspectRatio")))
        format.insert(QStringLiteral("aspect_ratio"), params.value(QStringLiteral("aspectRatio")));
    format.insert(QStringLiteral("resolution"), params.value(QStringLiteral("resolution")).toString(QStringLiteral("720p")));
    if (params.contains(QStringLiteral("duration")) && (video.isEmpty() || job->capability() == Cap::VideoExtend))
        format.insert(QStringLiteral("duration"), QStringLiteral("%1s").arg(params.value(QStringLiteral("duration")).toInt()));
    const QJsonObject body{{QStringLiteral("model"), job->model},
                           {QStringLiteral("input"), input},
                           {QStringLiteral("response_format"), format}};
    job->setProgress(-1, tr("Generating video (this can take a few minutes)…"));
    net::onFinished(postJson(QUrl(kBase + QStringLiteral("/interactions")), headers(), body, 30 * 60 * 1000), job,
                    [this, job](const net::Response &r) {
        if (!r.ok()) {
            job->fail(r.errorMessage());
            return;
        }
        // Prefer the model's output step so an echoed input video is never mistaken for the result.
        QJsonArray outputSteps;
        for (const auto &s : r.json().value(QStringLiteral("steps")).toArray())
            if (s.toObject().value(QStringLiteral("type")).toString() == QLatin1String("model_output"))
                outputSteps.append(s);
        auto anyBlock = findBlock(outputSteps, QStringLiteral("video"));
        if (anyBlock.isEmpty())
            anyBlock = findBlock(r.json().value(QStringLiteral("outputs")), QStringLiteral("video"));
        if (anyBlock.isEmpty() && job->refVideo().isEmpty())
            anyBlock = findBlock(QJsonValue(r.json()), QStringLiteral("video"));
        if (anyBlock.isEmpty()) {
            job->fail(tr("Gemini returned no video."));
            return;
        }
        const QString data = anyBlock.value(QStringLiteral("data")).toString();
        if (!data.isEmpty()) {
            const QString path = saveOutput(job, QByteArray::fromBase64(data.toLatin1()), QStringLiteral("mp4"));
            if (path.isEmpty())
                job->fail(tr("Could not save the video."));
            else
                job->succeed({path});
            return;
        }
        finishVideoFromUri(job, anyBlock.value(QStringLiteral("uri")).toString(), 0);
    });
}

void GoogleProvider::finishVideoFromUri(Job *job, const QString &uri, int attempt)
{
    // Either a direct download URL or a Files API resource ("files/abc") that may still be processing.
    if (uri.startsWith(QLatin1String("http")) && !uri.contains(QLatin1String("/files/"))) {
        download(job, QUrl(uri), headers(), QStringLiteral("mp4"), [job](const QString &p) { job->succeed({p}); });
        return;
    }
    QString name = uri.mid(uri.indexOf(QLatin1String("files/")));
    if (name.contains(QLatin1Char(':')))
        name = name.left(name.indexOf(QLatin1Char(':')));
    net::onFinished(getReq(QUrl(kBase + QLatin1Char('/') + name), headers()), job, [this, job, uri, name, attempt](const net::Response &r) {
        const QString state = r.json().value(QStringLiteral("state")).toString();
        if (r.ok() && state != QLatin1String("ACTIVE") && state != QLatin1String("FAILED") && attempt < 120) {
            later(job, 5000, [this, job, uri, attempt] { finishVideoFromUri(job, uri, attempt + 1); });
            return;
        }
        if (state == QLatin1String("FAILED")) {
            job->fail(tr("Gemini could not process the video file."));
            return;
        }
        QUrl url(kBase + QLatin1Char('/') + name + QStringLiteral(":download"));
        url.setQuery(QStringLiteral("alt=media"));
        download(job, url, headers(), QStringLiteral("mp4"), [job](const QString &p) { job->succeed({p}); });
    });
}

} // namespace director

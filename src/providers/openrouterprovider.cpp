// SPDX-License-Identifier: MIT
#include "openrouterprovider.h"

#include "../jobs/job.h"

#include <QNetworkReply>
#include <QUrlQuery>

#include <utility>

namespace director {

namespace {
const QString kBase = QStringLiteral("https://openrouter.ai/api/v1");

QString videoUrlFrom(const QJsonObject &o)
{
    for (const char *k : {"unsigned_urls", "urls"}) {
        const auto arr = o.value(QLatin1String(k)).toArray();
        if (!arr.isEmpty())
            return arr.first().toString();
    }
    const auto output = o.value(QStringLiteral("output"));
    if (output.isObject())
        return videoUrlFrom(output.toObject());
    if (output.isArray() && !output.toArray().isEmpty()) {
        const auto first = output.toArray().first();
        return first.isString() ? first.toString() : first.toObject().value(QStringLiteral("url")).toString();
    }
    return o.value(QStringLiteral("video_url")).toString();
}
} // namespace

QString OpenRouterProvider::description() const
{
    return tr("Chat, image and video models from many labs behind one key. The model list is "
              "fetched from OpenRouter once a key is set.");
}

net::Headers OpenRouterProvider::headers() const
{
    return {{"Authorization", "Bearer " + apiKey().toUtf8()},
            {"HTTP-Referer", "https://github.com/cd-4/genesis-studio"},
            {"X-Title", "Genesis Studio"}};
}

QList<ModelInfo> OpenRouterProvider::builtInModels() const
{
    const QStringList ar{QStringLiteral("16:9"), QStringLiteral("9:16"), QStringLiteral("1:1")};
    auto video = [&](const char *id, const char *name) {
        return ModelInfo{this->id(), QLatin1String(id), QLatin1String(name), {Cap::Video, Cap::VideoExtend}, 3, false, ar, {4, 6, 8},
                         QStringLiteral("Extends only clips that were generated through OpenRouter.")}.frames(true, true);
    };
    return {
        ModelInfo{id(), QStringLiteral("google/gemini-3.1-flash-image"), QStringLiteral("Gemini 3.1 Flash Image (Nano Banana 2)"), {Cap::Image, Cap::ImageEdit}, 14, false, ar, {}, {}},
        video("google/veo-3.1", "Veo 3.1"),
        video("bytedance/seedance-2.0", "Seedance 2.0"),
        video("minimax/hailuo-3", "Hailuo 3"),
        video("alibaba/wan-3.0", "Wan 3.0"),
    };
}

void OpenRouterProvider::refreshModels()
{
    if (!ready())
        return;
    QUrl url(kBase + QStringLiteral("/models"));
    url.setQuery(QStringLiteral("output_modalities=all"));
    net::onFinished(getReq(url, headers()), this, [this](const net::Response &r) {
        if (!r.ok()) {
            emit message(tr("OpenRouter models: %1").arg(r.errorMessage()));
            return;
        }
        QList<ModelInfo> list;
        for (const auto &v : r.json().value(QStringLiteral("data")).toArray()) {
            const auto m = v.toObject();
            const auto arch = m.value(QStringLiteral("architecture")).toObject();
            const auto out = arch.value(QStringLiteral("output_modalities")).toArray();
            const auto in = arch.value(QStringLiteral("input_modalities")).toArray();
            ModelInfo info;
            info.id = m.value(QStringLiteral("id")).toString();
            info.name = m.value(QStringLiteral("name")).toString();
            if (out.contains(QStringLiteral("image"))) {
                info.caps << Cap::Image;
                if (in.contains(QStringLiteral("image"))) {
                    info.caps << Cap::ImageEdit;
                    info.maxRefImages = 4;
                }
            } else if (out.contains(QStringLiteral("video"))) {
                info.caps << Cap::Video;
                info.maxRefImages = 3;
            } else if (out.contains(QStringLiteral("text"))) {
                info.caps << Cap::Chat;
            }
            if (!info.caps.isEmpty() && !info.id.isEmpty())
                list << info;
        }
        m_fetched = list;
        // Video models live in their own listing.
        net::onFinished(getReq(QUrl(kBase + QStringLiteral("/videos/models")), headers()), this, [this](const net::Response &vr) {
            if (vr.ok()) {
                for (const auto &v : vr.json().value(QStringLiteral("data")).toArray()) {
                    const auto m = v.toObject();
                    ModelInfo info;
                    info.id = m.value(QStringLiteral("id")).toString();
                    info.name = m.value(QStringLiteral("name")).toString();
                    info.caps << Cap::Video;
                    info.maxRefImages = 3;
                    if (!info.id.isEmpty())
                        m_fetched << info;
                }
            }
            emit modelsChanged();
        });
    });
}

ChatStream *OpenRouterProvider::chat(const QString &model, const QJsonArray &messages, const QJsonArray &tools)
{
    QJsonObject body{{QStringLiteral("model"), model}, {QStringLiteral("messages"), messages}};
    if (!tools.isEmpty())
        body.insert(QStringLiteral("tools"), tools);
    return new OpenAIChatStream(nam(), QUrl(kBase + QStringLiteral("/chat/completions")), headers(), body, this);
}

void OpenRouterProvider::start(Job *job)
{
    if (failIfNoKey(job))
        return;
    const QString cap = job->capability();
    if (cap == Cap::Image || cap == Cap::ImageEdit)
        startImage(job);
    else if (cap == Cap::Video || cap == Cap::VideoExtend)
        startVideo(job);
    else
        job->fail(tr("OpenRouter cannot do \"%1\" in Genesis Studio yet.").arg(cap));
}

void OpenRouterProvider::startImage(Job *job)
{
    QJsonArray content{QJsonObject{{QStringLiteral("type"), QStringLiteral("text")}, {QStringLiteral("text"), job->prompt()}}};
    for (const QString &ref : job->refs())
        content.append(QJsonObject{{QStringLiteral("type"), QStringLiteral("image_url")},
                                   {QStringLiteral("image_url"), QJsonObject{{QStringLiteral("url"), net::dataUri(ref)}}}});
    QJsonObject body{{QStringLiteral("model"), job->model},
                     {QStringLiteral("modalities"), QJsonArray{QStringLiteral("image"), QStringLiteral("text")}},
                     {QStringLiteral("messages"), QJsonArray{QJsonObject{{QStringLiteral("role"), QStringLiteral("user")}, {QStringLiteral("content"), content}}}}};
    const QString ar = job->params().value(QStringLiteral("aspectRatio")).toString();
    if (!ar.isEmpty())
        body.insert(QStringLiteral("image_config"), QJsonObject{{QStringLiteral("aspect_ratio"), ar}});
    job->setProgress(-1, tr("Generating image…"));
    net::onFinished(postJson(QUrl(kBase + QStringLiteral("/chat/completions")), headers(), body, 300000), job,
                    [this, job](const net::Response &r) {
        if (!r.ok()) {
            job->fail(r.errorMessage());
            return;
        }
        const auto msg = r.json().value(QStringLiteral("choices")).toArray().at(0).toObject().value(QStringLiteral("message")).toObject();
        QStringList outputs;
        for (const auto &iv : msg.value(QStringLiteral("images")).toArray()) {
            const QString url = iv.toObject().value(QStringLiteral("image_url")).toObject().value(QStringLiteral("url")).toString();
            QString ext;
            const QByteArray bytes = net::decodeDataUri(url, &ext);
            if (!bytes.isEmpty()) {
                const QString path = saveOutput(job, bytes, ext);
                if (!path.isEmpty())
                    outputs << path;
            }
        }
        if (outputs.isEmpty())
            job->fail(tr("The model returned no image. %1").arg(msg.value(QStringLiteral("content")).toString().left(300)));
        else
            job->succeed(outputs);
    });
}

void OpenRouterProvider::startVideo(Job *job)
{
    QJsonObject body{{QStringLiteral("model"), job->model}, {QStringLiteral("prompt"), job->prompt()}};
    const auto params = job->params();
    if (params.contains(QStringLiteral("duration")))
        body.insert(QStringLiteral("duration"), params.value(QStringLiteral("duration")).toInt());
    if (params.contains(QStringLiteral("aspectRatio")))
        body.insert(QStringLiteral("aspect_ratio"), params.value(QStringLiteral("aspectRatio")));
    if (params.contains(QStringLiteral("resolution")))
        body.insert(QStringLiteral("resolution"), params.value(QStringLiteral("resolution")));
    QJsonArray refs;
    for (const QString &ref : job->refs())
        refs.append(QJsonObject{{QStringLiteral("type"), QStringLiteral("image_url")},
                                {QStringLiteral("image_url"), QJsonObject{{QStringLiteral("url"), net::dataUri(ref)}}}});
    if (!refs.isEmpty())
        body.insert(QStringLiteral("input_references"), refs);
    QJsonArray frames;
    for (const auto &[key, type] : {std::pair{QStringLiteral("firstFrame"), QStringLiteral("first_frame")},
                                    std::pair{QStringLiteral("lastFrame"), QStringLiteral("last_frame")}}) {
        const QString path = params.value(key).toString();
        if (!path.isEmpty())
            frames.append(QJsonObject{{QStringLiteral("type"), QStringLiteral("image_url")},
                                      {QStringLiteral("image_url"), QJsonObject{{QStringLiteral("url"), net::dataUri(path)}}},
                                      {QStringLiteral("frame_type"), type}});
    }
    if (!frames.isEmpty())
        body.insert(QStringLiteral("frame_images"), frames);
    if (job->capability() == Cap::VideoExtend) {
        // OpenRouter extends its own earlier jobs rather than arbitrary uploaded videos.
        const QString previous = params.value(QStringLiteral("previousJobId")).toString();
        if (previous.isEmpty() || params.value(QStringLiteral("previousProvider")).toString() != id()) {
            job->fail(tr("OpenRouter can only extend clips it generated itself. Pick Gemini Omni or Grok to extend this clip."));
            return;
        }
        body.insert(QStringLiteral("previous_job_id"), previous);
    }
    job->setProgress(-1, tr("Submitting video job…"));
    net::onFinished(postJson(QUrl(kBase + QStringLiteral("/videos")), headers(), body), job, [this, job](const net::Response &r) {
        if (!r.ok()) {
            job->fail(r.errorMessage());
            return;
        }
        const auto j = r.json();
        QString polling = j.value(QStringLiteral("polling_url")).toString();
        const QString id = j.value(QStringLiteral("id")).toString();
        if (polling.isEmpty() && !id.isEmpty())
            polling = kBase + QStringLiteral("/videos/") + id;
        if (polling.isEmpty()) {
            job->fail(tr("OpenRouter did not return a job id."));
            return;
        }
        job->setState({{QStringLiteral("pollingUrl"), polling}, {QStringLiteral("id"), id}, {QStringLiteral("remoteJobId"), id}});
        job->setProgress(-1, tr("Queued at OpenRouter"));
        later(job, 5000, [this, job] { pollVideo(job); });
    });
}

void OpenRouterProvider::resume(Job *job)
{
    // The polling URL comes from a file on disk: only ever send our key back to OpenRouter.
    const QUrl url(job->state.value(QStringLiteral("pollingUrl")).toString());
    if (url.scheme() != QLatin1String("https")
        || (url.host() != QLatin1String("openrouter.ai") && !url.host().endsWith(QLatin1String(".openrouter.ai")))) {
        job->fail(tr("This job's saved state does not point at OpenRouter; not resuming it."));
        return;
    }
    if (job->state.value(QStringLiteral("pollingUrl")).toString().isEmpty()) {
        Provider::resume(job);
        return;
    }
    pollVideo(job);
}

void OpenRouterProvider::pollVideo(Job *job)
{
    const QUrl url(job->state.value(QStringLiteral("pollingUrl")).toString());
    net::onFinished(getReq(url, headers()), job, [this, job](const net::Response &r) {
        if (!r.ok()) {
            if (r.status >= 500 || r.status == 0 || r.status == 429) { // transient
                later(job, 10000, [this, job] { pollVideo(job); });
                return;
            }
            job->fail(r.errorMessage());
            return;
        }
        const auto j = r.json();
        const QString status = j.value(QStringLiteral("status")).toString();
        if (status == QLatin1String("completed") || status == QLatin1String("succeeded")) {
            const QString url = videoUrlFrom(j);
            if (url.isEmpty()) {
                job->fail(tr("Finished, but no video URL was returned."));
                return;
            }
            download(job, QUrl(url), headers(), QStringLiteral("mp4"), [job](const QString &path) { job->succeed({path}); });
            return;
        }
        if (status == QLatin1String("failed") || status == QLatin1String("cancelled") || status == QLatin1String("expired")) {
            QString err = j.value(QStringLiteral("error")).isObject()
                              ? j.value(QStringLiteral("error")).toObject().value(QStringLiteral("message")).toString()
                              : j.value(QStringLiteral("error")).toString();
            job->fail(tr("Video job %1. %2").arg(status, err));
            return;
        }
        const double progress = j.value(QStringLiteral("progress")).toDouble(-1);
        job->setProgress(progress > 1 ? progress / 100.0 : progress, tr("OpenRouter: %1").arg(status.isEmpty() ? tr("working") : status));
        later(job, 5000, [this, job] { pollVideo(job); });
    });
}

// Balance: a normal key sees only its own spending limit (the account's credits need a
// management key), so this shows what is left under the key's limit, or its usage if unlimited.
void OpenRouterProvider::fetchBalance(BalanceCallback done)
{
    net::onFinished(getReq(QUrl(kBase + QStringLiteral("/key")), headers(), 30000), this, [done](const net::Response &r) {
        const auto d = r.json().value(QStringLiteral("data")).toObject();
        if (!r.ok() || d.isEmpty()) {
            done({{QStringLiteral("error"), r.errorMessage()}});
            return;
        }
        const double used = d.value(QStringLiteral("usage")).toDouble();
        const QJsonValue remaining = d.value(QStringLiteral("limit_remaining"));
        if (remaining.isDouble()) {
            const double left = remaining.toDouble();
            done({{QStringLiteral("text"), QStringLiteral("$%1").arg(left, 0, 'f', 2)},
                  {QStringLiteral("amount"), left},
                  {QStringLiteral("low"), left < 2.0},
                  {QStringLiteral("detail"), tr("left under this key's limit; $%1 used").arg(used, 0, 'f', 2)}});
        } else {
            done({{QStringLiteral("text"), tr("$%1 used").arg(used, 0, 'f', 2)},
                  {QStringLiteral("detail"), tr("This key has no limit; OpenRouter shows the account balance only to management keys.")}});
        }
    });
}

} // namespace director

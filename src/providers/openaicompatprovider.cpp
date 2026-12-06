// SPDX-License-Identifier: MIT
#include "openaicompatprovider.h"

#include "../jobs/job.h"

#include <QFile>
#include <QFileInfo>
#include <QHttpMultiPart>
#include <QNetworkAccessManager>
#include <QNetworkReply>

namespace director {

QJsonObject OpenAICompatProvider::Config::toJson() const
{
    return {{QStringLiteral("id"), id},
            {QStringLiteral("name"), name},
            {QStringLiteral("baseUrl"), baseUrl},
            {QStringLiteral("needsKey"), needsKey}};
}

OpenAICompatProvider::Config OpenAICompatProvider::Config::fromJson(const QJsonObject &o)
{
    Config c;
    c.id = o.value(QStringLiteral("id")).toString();
    c.name = o.value(QStringLiteral("name")).toString(c.id);
    c.baseUrl = o.value(QStringLiteral("baseUrl")).toString();
    c.needsKey = o.value(QStringLiteral("needsKey")).toBool(true);
    return c;
}

OpenAICompatProvider::OpenAICompatProvider(const Config &config, QNetworkAccessManager *nam,
                                           SecretStore *secrets, QObject *parent)
    : Provider(nam, secrets, parent)
    , m_config(config)
{
}

QString OpenAICompatProvider::description() const
{
    return tr("OpenAI-compatible server at %1").arg(m_config.baseUrl);
}

QUrl OpenAICompatProvider::url(const QString &path) const
{
    QString base = m_config.baseUrl.trimmed();
    while (base.endsWith(QLatin1Char('/')))
        base.chop(1);
    return QUrl(base + path);
}

net::Headers OpenAICompatProvider::headers() const
{
    const QString key = apiKey();
    if (key.isEmpty())
        return {};
    return {{"Authorization", "Bearer " + key.toUtf8()}};
}

void OpenAICompatProvider::refreshModels()
{
    if (!ready())
        return;
    net::onFinished(getReq(url(QStringLiteral("/models")), headers()), this, [this](const net::Response &r) {
        if (!r.ok())
            return; // many servers do not implement /models; user-added models still work
        QList<ModelInfo> list;
        for (const auto &v : r.json().value(QStringLiteral("data")).toArray()) {
            ModelInfo m;
            m.id = v.toObject().value(QStringLiteral("id")).toString();
            const QString lower = m.id.toLower();
            if (lower.contains(QLatin1String("image")) || lower.contains(QLatin1String("dall")))
                m.caps = {Cap::Image, Cap::ImageEdit};
            else if (lower.contains(QLatin1String("tts")))
                m.caps = {Cap::Voice};
            else if (lower.contains(QLatin1String("whisper")) || lower.contains(QLatin1String("transcribe")))
                m.caps = {Cap::Stt};
            else if (lower.contains(QLatin1String("embed")) || lower.contains(QLatin1String("moderation")))
                continue;
            else
                m.caps = {Cap::Chat};
            if (m.caps.contains(Cap::ImageEdit))
                m.maxRefImages = 4;
            if (!m.id.isEmpty())
                list << m;
        }
        m_fetched = list;
        emit modelsChanged();
    });
}

ChatStream *OpenAICompatProvider::chat(const QString &model, const QJsonArray &messages, const QJsonArray &tools)
{
    QJsonObject body{{QStringLiteral("model"), model}, {QStringLiteral("messages"), messages}};
    if (!tools.isEmpty())
        body.insert(QStringLiteral("tools"), tools);
    return new OpenAIChatStream(nam(), url(QStringLiteral("/chat/completions")), headers(), body, this);
}

void OpenAICompatProvider::start(Job *job)
{
    if (failIfNoKey(job))
        return;
    const QString cap = job->capability();
    if (cap == Cap::Image || cap == Cap::ImageEdit)
        startImage(job);
    else if (cap == Cap::Voice)
        startVoice(job);
    else if (cap == Cap::Stt)
        startStt(job);
    else
        job->fail(tr("%1 cannot do \"%2\" (OpenAI-compatible servers support chat, image, voice and transcription).").arg(name(), cap));
}

void OpenAICompatProvider::startImage(Job *job)
{
    auto handle = [this, job](const net::Response &r) {
        if (!r.ok()) {
            job->fail(r.errorMessage());
            return;
        }
        const auto item = r.json().value(QStringLiteral("data")).toArray().at(0).toObject();
        const QString b64 = item.value(QStringLiteral("b64_json")).toString();
        if (!b64.isEmpty()) {
            const QByteArray bytes = QByteArray::fromBase64(b64.toLatin1());
            const QString path = saveOutput(job, bytes, bytes.startsWith("\x89PNG") ? QStringLiteral("png") : QStringLiteral("jpg"));
            path.isEmpty() ? job->fail(tr("Could not save the image.")) : job->succeed({path});
        } else if (item.contains(QStringLiteral("url"))) {
            download(job, QUrl(item.value(QStringLiteral("url")).toString()), {}, QString(), [job](const QString &p) { job->succeed({p}); });
        } else {
            job->fail(tr("No image in the response."));
        }
    };
    job->setProgress(-1, tr("Generating image…"));
    const QStringList refs = job->refs();
    if (refs.isEmpty()) {
        const QJsonObject body{{QStringLiteral("model"), job->model}, {QStringLiteral("prompt"), job->prompt()}, {QStringLiteral("n"), 1}};
        net::onFinished(postJson(url(QStringLiteral("/images/generations")), headers(), body, 300000), job, handle);
        return;
    }
    auto *multi = new QHttpMultiPart(QHttpMultiPart::FormDataType);
    auto field = [multi](const QString &name, const QByteArray &value) {
        QHttpPart part;
        part.setHeader(QNetworkRequest::ContentDispositionHeader, QStringLiteral("form-data; name=\"%1\"").arg(name));
        part.setBody(value);
        multi->append(part);
    };
    field(QStringLiteral("model"), job->model.toUtf8());
    field(QStringLiteral("prompt"), job->prompt().toUtf8());
    for (const QString &ref : refs) {
        QHttpPart part;
        part.setHeader(QNetworkRequest::ContentDispositionHeader,
                       QStringLiteral("form-data; name=\"image[]\"; filename=\"%1\"").arg(QFileInfo(ref).fileName()));
        part.setHeader(QNetworkRequest::ContentTypeHeader, net::mimeFor(ref));
        part.setBody(net::readFile(ref));
        multi->append(part);
    }
    auto *reply = nam()->post(net::request(url(QStringLiteral("/images/edits")), headers(), 300000), multi);
    multi->setParent(reply);
    net::onFinished(reply, job, handle);
}

void OpenAICompatProvider::startVoice(Job *job)
{
    const auto params = job->params();
    const QJsonObject body{{QStringLiteral("model"), job->model},
                           {QStringLiteral("input"), params.value(QStringLiteral("text")).toString(job->prompt())},
                           {QStringLiteral("voice"), params.value(QStringLiteral("voiceId")).toString(QStringLiteral("alloy"))},
                           {QStringLiteral("response_format"), QStringLiteral("mp3")}};
    job->setProgress(-1, tr("Synthesizing speech…"));
    net::onFinished(postJson(url(QStringLiteral("/audio/speech")), headers(), body), job, [this, job](const net::Response &r) {
        if (!r.ok()) {
            job->fail(r.errorMessage());
            return;
        }
        const QString path = saveOutput(job, r.body, QStringLiteral("mp3"));
        path.isEmpty() ? job->fail(tr("Could not save audio.")) : job->succeed({path});
    });
}

void OpenAICompatProvider::startStt(Job *job)
{
    const QString file = job->params().value(QStringLiteral("audioFile")).toString();
    auto *multi = new QHttpMultiPart(QHttpMultiPart::FormDataType);
    QHttpPart model;
    model.setHeader(QNetworkRequest::ContentDispositionHeader, QStringLiteral("form-data; name=\"model\""));
    model.setBody(job->model.toUtf8());
    multi->append(model);
    QHttpPart filePart;
    filePart.setHeader(QNetworkRequest::ContentDispositionHeader,
                       QStringLiteral("form-data; name=\"file\"; filename=\"%1\"").arg(QFileInfo(file).fileName()));
    filePart.setHeader(QNetworkRequest::ContentTypeHeader, net::mimeFor(file));
    filePart.setBody(net::readFile(file));
    multi->append(filePart);
    auto *reply = nam()->post(net::request(url(QStringLiteral("/audio/transcriptions")), headers(), 300000), multi);
    multi->setParent(reply);
    job->setProgress(-1, tr("Transcribing…"));
    net::onFinished(reply, job, [job](const net::Response &r) {
        if (!r.ok()) {
            job->fail(r.errorMessage());
            return;
        }
        job->succeed({}, {{QStringLiteral("text"), r.json().value(QStringLiteral("text")).toString().trimmed()}});
    });
}

} // namespace director

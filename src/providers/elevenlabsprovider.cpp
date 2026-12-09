// SPDX-License-Identifier: MIT
#include "elevenlabsprovider.h"

#include "../jobs/job.h"

#include <QFile>
#include <QFileInfo>
#include <QHttpMultiPart>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QDateTime>
#include <QLocale>
#include <QUrlQuery>

namespace director {

namespace {
const QString kBase = QStringLiteral("https://api.elevenlabs.io");
}

QString ElevenLabsProvider::description() const
{
    return tr("Voices for your characters, and accurate dictation for the vibe and scene fields.");
}

net::Headers ElevenLabsProvider::headers() const
{
    return {{"xi-api-key", apiKey().toUtf8()}};
}

QList<ModelInfo> ElevenLabsProvider::builtInModels() const
{
    return {
        ModelInfo{id(), QStringLiteral("eleven_v4"), QStringLiteral("Eleven v4"), {Cap::Voice}, 0, false, {}, {}, {}},
        ModelInfo{id(), QStringLiteral("eleven_v4_turbo"), QStringLiteral("Eleven v4 Turbo"), {Cap::Voice}, 0, false, {}, {}, {}},
        ModelInfo{id(), QStringLiteral("eleven_multilingual_v2"), QStringLiteral("Eleven Multilingual v2"), {Cap::Voice}, 0, false, {}, {}, {}},
        ModelInfo{id(), QStringLiteral("scribe_v3"), QStringLiteral("Scribe v3"), {Cap::Stt}, 0, false, {}, {}, {}},
        ModelInfo{id(), QStringLiteral("scribe_v2"), QStringLiteral("Scribe v2"), {Cap::Stt}, 0, false, {}, {}, {}},
    };
}

void ElevenLabsProvider::refreshVoices()
{
    if (!ready())
        return;
    QUrl url(kBase + QStringLiteral("/v2/voices"));
    url.setQuery(QStringLiteral("page_size=100"));
    net::onFinished(getReq(url, headers()), this, [this](const net::Response &r) {
        if (!r.ok()) {
            emit message(tr("ElevenLabs voices: %1").arg(r.errorMessage()));
            return;
        }
        QJsonArray out;
        for (const auto &v : r.json().value(QStringLiteral("voices")).toArray()) {
            const auto o = v.toObject();
            out.append(QJsonObject{{QStringLiteral("id"), o.value(QStringLiteral("voice_id"))},
                                   {QStringLiteral("name"), o.value(QStringLiteral("name"))},
                                   {QStringLiteral("category"), o.value(QStringLiteral("category"))},
                                   {QStringLiteral("preview"), o.value(QStringLiteral("preview_url"))}});
        }
        m_voices = out;
        emit voicesChanged();
    });
}

void ElevenLabsProvider::start(Job *job)
{
    if (failIfNoKey(job))
        return;
    const QString cap = job->capability();
    const auto params = job->params();
    if (cap == Cap::Voice) {
        const QString voice = params.value(QStringLiteral("voiceId")).toString();
        if (voice.isEmpty()) {
            job->fail(tr("Pick a voice for this character first."));
            return;
        }
        QUrl url(kBase + QStringLiteral("/v1/text-to-speech/") + voice);
        url.setQuery(QStringLiteral("output_format=mp3_44100_128"));
        QJsonObject body{{QStringLiteral("text"), params.value(QStringLiteral("text")).toString(job->prompt())},
                         {QStringLiteral("model_id"), job->model}};
        if (params.contains(QStringLiteral("voiceSettings")))
            body.insert(QStringLiteral("voice_settings"), params.value(QStringLiteral("voiceSettings")));
        job->setProgress(-1, tr("Synthesizing speech…"));
        net::onFinished(postJson(url, headers(), body), job, [this, job](const net::Response &r) {
            if (!r.ok()) {
                job->fail(r.errorMessage());
                return;
            }
            const QString path = saveOutput(job, r.body, QStringLiteral("mp3"));
            path.isEmpty() ? job->fail(tr("Could not save audio.")) : job->succeed({path});
        });
        return;
    }
    if (cap == Cap::Stt) {
        const QString file = params.value(QStringLiteral("audioFile")).toString();
        auto *f = new QFile(file);
        if (!f->open(QIODevice::ReadOnly)) {
            delete f;
            job->fail(tr("Cannot read the recording."));
            return;
        }
        auto *multi = new QHttpMultiPart(QHttpMultiPart::FormDataType);
        QHttpPart model;
        model.setHeader(QNetworkRequest::ContentDispositionHeader, QStringLiteral("form-data; name=\"model_id\""));
        model.setBody(job->model.toUtf8());
        multi->append(model);
        QHttpPart filePart;
        filePart.setHeader(QNetworkRequest::ContentDispositionHeader,
                           QStringLiteral("form-data; name=\"file\"; filename=\"%1\"").arg(QFileInfo(file).fileName()));
        filePart.setHeader(QNetworkRequest::ContentTypeHeader, net::mimeFor(file));
        filePart.setBodyDevice(f);
        f->setParent(multi);
        multi->append(filePart);
        auto *reply = nam()->post(net::request(QUrl(kBase + QStringLiteral("/v1/speech-to-text")), headers(), 300000), multi);
        multi->setParent(reply);
        job->setProgress(-1, tr("Transcribing…"));
        net::onFinished(reply, job, [job](const net::Response &r) {
            if (!r.ok()) {
                job->fail(r.errorMessage());
                return;
            }
            QString text = r.json().value(QStringLiteral("text")).toString();
            if (text.isEmpty())
                for (const auto &t : r.json().value(QStringLiteral("transcripts")).toArray())
                    text += t.toObject().value(QStringLiteral("text")).toString() + QLatin1Char(' ');
            job->succeed({}, {{QStringLiteral("text"), text.trimmed()}});
        });
        return;
    }
    job->fail(tr("ElevenLabs cannot do \"%1\".").arg(cap));
}

// Balance: characters left in the subscription period.
void ElevenLabsProvider::fetchBalance(BalanceCallback done)
{
    net::onFinished(getReq(QUrl(kBase + QStringLiteral("/v1/user/subscription")), headers(), 30000), this, [done](const net::Response &r) {
        const auto o = r.json();
        if (!r.ok() || !o.contains(QStringLiteral("character_limit"))) {
            done({{QStringLiteral("error"), r.errorMessage()}});
            return;
        }
        const qint64 limit = o.value(QStringLiteral("character_limit")).toInteger();
        const qint64 left = std::max<qint64>(0, limit - o.value(QStringLiteral("character_count")).toInteger());
        QString detail = tr("%L1 of %L2 characters left").arg(left).arg(limit);
        if (const qint64 reset = o.value(QStringLiteral("next_character_count_reset_unix")).toInteger(); reset > 0)
            detail += tr(", resets %1").arg(QLocale().toString(QDateTime::fromSecsSinceEpoch(reset).date(), QLocale::ShortFormat));
        done({{QStringLiteral("text"), tr("%L1 chars").arg(left)},
              {QStringLiteral("amount"), double(left)},
              {QStringLiteral("low"), limit > 0 && left < limit / 10},
              {QStringLiteral("detail"), detail}});
    });
}

} // namespace director

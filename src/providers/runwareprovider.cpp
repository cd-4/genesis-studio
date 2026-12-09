// SPDX-License-Identifier: MIT
#include "runwareprovider.h"

#include "../jobs/job.h"

#include <QJsonDocument>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QRegularExpression>
#include <QSize>
#include <QUuid>

#include <cmath>

namespace director {

namespace {
const QString kUrl = QStringLiteral("https://api.runware.ai/v1");

// Width and height per aspect ratio. Runware rejects sizes a model does not support, so models
// with fixed size lists get their own table (from each model's page in Runware's docs).
QSize pick(const QString &ar, QSize wide, QSize square, QSize tall, QSize four3, QSize three4)
{
    if (ar == QLatin1String("9:16")) return tall;
    if (ar == QLatin1String("1:1")) return square;
    if (ar == QLatin1String("4:3")) return four3;
    if (ar == QLatin1String("3:4")) return three4;
    return wide;
}

QSize imageSize(const QString &model, const QString &ar)
{
    if (model.startsWith(QLatin1String("google:4@"))) // Nano Banana 2 / Pro, 1K
        return pick(ar, {1376, 768}, {1024, 1024}, {768, 1376}, {1200, 896}, {896, 1200});
    if (model.startsWith(QLatin1String("bytedance:seedream"))) // 2K
        return pick(ar, {2560, 1440}, {2048, 2048}, {1440, 2560}, {2304, 1728}, {1728, 2304});
    return pick(ar, {1536, 864}, {1024, 1024}, {864, 1536}, {1280, 960}, {960, 1280}); // multiples of 16
}

QSize videoSize(const QString &model, const QString &ar, const QString &resolution)
{
    const bool hd = resolution == QLatin1String("1080p") && !model.endsWith(QLatin1String("-flash"));
    if (model.startsWith(QLatin1String("klingai:"))) // Kling 3 Pro: 1080p only
        return pick(ar, {1920, 1080}, {1440, 1440}, {1080, 1920}, {1920, 1080}, {1080, 1920});
    if (model.startsWith(QLatin1String("bytedance:seedance")))
        return hd ? pick(ar, {1920, 1080}, {1440, 1440}, {1080, 1920}, {1664, 1248}, {1248, 1664})
                  : pick(ar, {1280, 720}, {960, 960}, {720, 1280}, {1112, 834}, {834, 1112});
    // Veo and the rest: 16:9 or 9:16 only.
    const bool tall = ar == QLatin1String("9:16") || ar == QLatin1String("3:4");
    if (hd)
        return tall ? QSize(1080, 1920) : QSize(1920, 1080);
    return tall ? QSize(720, 1280) : QSize(1280, 720);
}

QList<int> seconds(int from, int to)
{
    QList<int> all;
    for (int s = from; s <= to; ++s)
        all << s;
    return all;
}

int snapDuration(const QList<int> &allowed, int want)
{
    int best = allowed.first();
    for (int d : allowed)
        if (std::abs(d - want) < std::abs(best - want))
            best = d;
    return best;
}

// MiniMax needs a voice; used when the character has none.
const QString kDefaultVoice = QStringLiteral("English_expressive_narrator");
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
        ModelInfo{id(), QStringLiteral("klingai:kling@o1-standard"), QStringLiteral("Kling O1 (video edit)"), {Cap::VideoEdit}, 4, true, {}, {},
                  QStringLiteral("Edits a video from an instruction; keeps its size, length and sound.")},
        ModelInfo{id(), QStringLiteral("bytedance:seedance@2.5-flash"), QStringLiteral("Seedance 2.5 Flash"), {Cap::Video, Cap::VideoEdit}, 9, true, imgAr, seconds(4, 30),
                  QStringLiteral("Edits keep the video's length; 720p at most.")}.frames(true, true),
        ModelInfo{id(), QStringLiteral("bytedance:seedance@2.5"), QStringLiteral("Seedance 2.5"), {Cap::Video, Cap::VideoEdit}, 9, true, imgAr, seconds(4, 30),
                  QStringLiteral("Edits keep the video's length.")}.frames(true, true),
        ModelInfo{id(), QStringLiteral("bytedance:seedance@2.0"), QStringLiteral("Seedance 2.0"), {Cap::Video}, 9, false, imgAr, {4, 5, 6, 8, 10, 12, 15}, {}}.frames(true, true),
        // Kling 3 Pro takes reference images only for motion control (with a driving video), so
        // character and location sheets are not sent: it works from the prompt and the frames.
        ModelInfo{id(), QStringLiteral("klingai:kling-video@3-pro"), QStringLiteral("Kling 3 Pro"), {Cap::Video}, 0, false,
                  {QStringLiteral("16:9"), QStringLiteral("1:1"), QStringLiteral("9:16")}, seconds(3, 15),
                  QStringLiteral("1080p only. No reference sheets: use Kling 3 Omni Pro to keep characters on model.")}.frames(true, true),
        // Kling 3 Omni Pro: up to 7 reference images, or 6 plus a first frame.
        ModelInfo{id(), QStringLiteral("klingai:kling-video@o3-pro"), QStringLiteral("Kling 3 Omni Pro"), {Cap::Video}, 7, false,
                  {QStringLiteral("16:9"), QStringLiteral("1:1"), QStringLiteral("9:16")}, seconds(3, 15),
                  QStringLiteral("1080p only. With reference sheets, only a first frame (no last frame) is used.")}.frames(true, true),
        ModelInfo{id(), QStringLiteral("minimax:speech@2.8"), QStringLiteral("MiniMax Speech 2.8"), {Cap::Voice}, 0, false, {}, {}, {}},
    };
}

QJsonArray RunwareProvider::voices() const
{
    QJsonArray out;
    for (const char *v : {"English_expressive_narrator", "English_CaptivatingStoryteller", "English_CalmWoman",
                          "English_ConfidentWoman", "English_Wiselady", "English_radiant_girl", "English_Kind-heartedGirl",
                          "English_Comedian"}) {
        const QString id = QString::fromLatin1(v);
        QString name = id.mid(8);
        name.replace(QLatin1Char('_'), QLatin1Char(' '));
        out.append(QJsonObject{{QStringLiteral("id"), id}, {QStringLiteral("name"), name}, {QStringLiteral("category"), QStringLiteral("MiniMax")}});
    }
    return out;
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
        QString voice = params.value(QStringLiteral("voiceId")).toString();
        if (voice.isEmpty())
            voice = kDefaultVoice;
        speech.insert(QStringLiteral("voice"), voice);
        task.insert(QStringLiteral("speech"), speech);
        return task;
    }

    QJsonObject inputs;
    QJsonArray refs;
    for (const QString &r : job->refs())
        refs.append(net::dataUri(r));

    if (cap == Cap::Image || cap == Cap::ImageEdit) {
        const QSize size = imageSize(job->model, ar);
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
        const QSize size = videoSize(job->model, ar, params.value(QStringLiteral("resolution")).toString());
        task.insert(QStringLiteral("taskType"), QStringLiteral("videoInference"));
        task.insert(QStringLiteral("positivePrompt"), job->prompt());
        task.insert(QStringLiteral("width"), size.width());
        task.insert(QStringLiteral("height"), size.height());
        task.insert(QStringLiteral("outputFormat"), QStringLiteral("MP4"));
        task.insert(QStringLiteral("numberResults"), 1);
        task.insert(QStringLiteral("deliveryMethod"), QStringLiteral("async"));
        QJsonArray frames;
        if (const QString f = params.value(QStringLiteral("firstFrame")).toString(); !f.isEmpty())
            frames.append(QJsonObject{{QStringLiteral("image"), net::dataUri(f)}, {QStringLiteral("frame"), QStringLiteral("first")}});
        if (const QString f = params.value(QStringLiteral("lastFrame")).toString(); !f.isEmpty())
            frames.append(QJsonObject{{QStringLiteral("image"), net::dataUri(f)}, {QStringLiteral("frame"), QStringLiteral("last")}});
        if (job->model == QLatin1String("klingai:kling-video@o3-pro") && !refs.isEmpty()) {
            // Kling 3 Omni takes references and frames together: at most one frame, and then at
            // most 6 references (7 without a frame).
            if (frames.size() > 1)
                frames = QJsonArray{frames.first()};
            while (refs.size() > (frames.isEmpty() ? 7 : 6))
                refs.removeLast();
            if (!frames.isEmpty())
                inputs.insert(QStringLiteral("frameImages"), frames);
            inputs.insert(QStringLiteral("referenceImages"), refs);
        } else if (!frames.isEmpty()) {
            // Elsewhere Runware does not allow frame images and reference images together; frames win.
            inputs.insert(QStringLiteral("frameImages"), frames);
        } else if (!refs.isEmpty() && job->model != QLatin1String("klingai:kling-video@3-pro")) {
            // (Kling 3 Pro accepts reference images only for motion control.)
            inputs.insert(QStringLiteral("referenceImages"), refs);
        }
        if ((cap == Cap::VideoExtend || cap == Cap::VideoEdit) && !job->refVideo().isEmpty())
            inputs.insert(QStringLiteral("video"), net::dataUri(job->refVideo()));
        if (!inputs.isEmpty())
            task.insert(QStringLiteral("inputs"), inputs);
        const bool extending = (cap == Cap::VideoExtend || cap == Cap::VideoEdit) && !job->refVideo().isEmpty();
        // Seedance 2.5 edits in place when told to: settings.operation "edit", duration "auto"
        // (the source's length), and a prompt that addresses the source as @Video1 and leads
        // with an edit verb.
        if (cap == Cap::VideoEdit && extending && job->model.startsWith(QLatin1String("bytedance:seedance@2.5"))) {
            QString prompt = job->prompt();
            const QString lead = QStringLiteral("Edit the attached video.");
            prompt = prompt.startsWith(lead) ? QStringLiteral("Edit @Video1:") + prompt.mid(lead.size())
                                             : QStringLiteral("Edit @Video1: ") + prompt;
            task.insert(QStringLiteral("positivePrompt"), prompt);
            task.insert(QStringLiteral("settings"), QJsonObject{{QStringLiteral("operation"), QStringLiteral("edit")}});
            task.insert(QStringLiteral("duration"), QStringLiteral("auto"));
            task.insert(QStringLiteral("resolution"), params.value(QStringLiteral("resolution")).toString(QStringLiteral("720p")));
            task.remove(QStringLiteral("width"));
            task.remove(QStringLiteral("height"));
            return task;
        }
        const int want = params.value(QStringLiteral("duration")).toInt(0);
        int duration = want;
        if (cap == Cap::VideoEdit && extending) {
            duration = 0; // an edit keeps the input's length (Kling O1 rejects duration here)
        } else if (job->model.startsWith(QLatin1String("google:3@"))) {
            // Veo: 8 s with reference images, 7 s when extending, otherwise 4, 6 or 8.
            if (extending)
                duration = 7;
            else if (inputs.contains(QStringLiteral("referenceImages")))
                duration = 8;
            else
                duration = snapDuration({4, 6, 8}, want > 0 ? want : 8);
        } else if (want > 0 && job->model.startsWith(QLatin1String("klingai:"))) {
            duration = std::clamp(want, 3, 15);
        } else if (want > 0 && job->model.startsWith(QLatin1String("bytedance:seedance@2.5"))) {
            duration = std::clamp(want, 4, 30);
        } else if (want > 0 && job->model.startsWith(QLatin1String("bytedance:seedance"))) {
            duration = std::clamp(want, 4, 15);
        }
        if (duration > 0)
            task.insert(QStringLiteral("duration"), duration);
        // Extending continues the input clip at its own size: width/height are rejected.
        if (extending) {
            task.remove(QStringLiteral("width"));
            task.remove(QStringLiteral("height"));
        }
        if (cap == Cap::VideoEdit && extending && job->model.startsWith(QLatin1String("klingai:")))
            task.insert(QStringLiteral("providerSettings"), QJsonObject{{QStringLiteral("klingai"), QJsonObject{{QStringLiteral("keepOriginalSound"), true}}}});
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
        job->fail(tr("Runware cannot do \"%1\" in Genesis Studio yet.").arg(cap));
        return;
    }
    const QString uuid = QUuid::createUuid().toString(QUuid::WithoutBraces);
    job->setState({{QStringLiteral("taskUUID"), uuid}});
    uploadVideos(job, buildTask(job, uuid));
}

void RunwareProvider::uploadVideos(Job *job, QJsonObject task)
{
    // Video inputs take a URL or a Runware media UUID: upload inline videos first (mediaStorage).
    auto inputs = task.value(QStringLiteral("inputs")).toObject();
    QString field;
    int index = -1;
    if (inputs.value(QStringLiteral("video")).toString().startsWith(QLatin1String("data:"))) {
        field = QStringLiteral("video");
    } else {
        const auto refs = inputs.value(QStringLiteral("referenceVideos")).toArray();
        for (int i = 0; i < refs.size() && index < 0; ++i)
            if (refs[i].toString().startsWith(QLatin1String("data:"))) {
                field = QStringLiteral("referenceVideos");
                index = i;
            }
    }
    if (field.isEmpty()) {
        send(job, task);
        return;
    }
    const QString data = index < 0 ? inputs.value(field).toString() : inputs.value(field).toArray().at(index).toString();
    const QString uploadId = QUuid::createUuid().toString(QUuid::WithoutBraces);
    const QJsonObject upload{{QStringLiteral("taskType"), QStringLiteral("mediaStorage")},
                             {QStringLiteral("taskUUID"), uploadId},
                             {QStringLiteral("operation"), QStringLiteral("upload")},
                             {QStringLiteral("media"), data}};
    job->setProgress(-1, tr("Uploading video to Runware…"));
    auto req = net::request(QUrl(kUrl), headers(), 600000);
    req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    auto *reply = nam()->post(req, QJsonDocument(QJsonArray{upload}).toJson(QJsonDocument::Compact));
    net::onFinished(reply, job, [this, job, task, field, index, uploadId](const net::Response &r) mutable {
        for (const auto &ev : r.json().value(QStringLiteral("errors")).toArray()) {
            job->fail(tr("Runware upload: %1").arg(ev.toObject().value(QStringLiteral("message")).toString()));
            return;
        }
        QString media;
        for (const auto &dv : r.json().value(QStringLiteral("data")).toArray())
            if (dv.toObject().value(QStringLiteral("taskUUID")).toString() == uploadId)
                media = dv.toObject().value(QStringLiteral("mediaUUID")).toString();
        if (!r.ok() || media.isEmpty()) {
            job->fail(r.ok() ? tr("Runware upload returned no media id.") : r.errorMessage());
            return;
        }
        auto inputs = task.value(QStringLiteral("inputs")).toObject();
        if (index < 0) {
            inputs.insert(field, media);
        } else {
            auto arr = inputs.value(field).toArray();
            arr[index] = media;
            inputs.insert(field, arr);
        }
        task.insert(QStringLiteral("inputs"), inputs);
        uploadVideos(job, task); // any further inline videos, then send
    });
}

QSize RunwareProvider::closestSupportedSize(const QString &message, QSize want)
{
    static const QRegularExpression re(QStringLiteral("'(\\d+)x(\\d+)'"));
    QSize best;
    double bestScore = 1e9;
    const double wantRatio = std::log(double(want.width()) / want.height());
    const double wantArea = std::log(double(want.width()) * want.height());
    for (auto it = re.globalMatch(message); it.hasNext();) {
        const auto m = it.next();
        const QSize s(m.captured(1).toInt(), m.captured(2).toInt());
        if (s.isEmpty())
            continue;
        // Aspect ratio matters most, then size.
        const double score = std::abs(std::log(double(s.width()) / s.height()) - wantRatio) * 10
                             + std::abs(std::log(double(s.width()) * s.height()) - wantArea);
        if (score < bestScore) {
            bestScore = score;
            best = s;
        }
    }
    return best;
}

void RunwareProvider::send(Job *job, const QJsonObject &task)
{
    job->setProgress(-1, tr("Sending to Runware…"));
    auto req = net::request(QUrl(kUrl), headers(), 600000);
    req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    QJsonObject body = task;
    body.remove(QStringLiteral("sizeRetried"));
    auto *reply = nam()->post(req, QJsonDocument(QJsonArray{body}).toJson(QJsonDocument::Compact));
    net::onFinished(reply, job, [this, job, task](const net::Response &r) {
        if (!r.ok() && r.json().value(QStringLiteral("errors")).toArray().isEmpty()) {
            job->fail(r.errorMessage());
            return;
        }
        // An unsupported size comes back with the list of supported ones: retry once with the closest.
        if (!task.value(QStringLiteral("sizeRetried")).toBool() && task.contains(QStringLiteral("width"))) {
            for (const auto &ev : r.json().value(QStringLiteral("errors")).toArray()) {
                const QString msg = ev.toObject().value(QStringLiteral("message")).toString();
                if (!msg.contains(QLatin1String("Supported values")))
                    continue;
                const QSize size = closestSupportedSize(msg, {task.value(QStringLiteral("width")).toInt(), task.value(QStringLiteral("height")).toInt()});
                if (size.isEmpty())
                    break;
                QJsonObject retry = task;
                retry.insert(QStringLiteral("width"), size.width());
                retry.insert(QStringLiteral("height"), size.height());
                retry.insert(QStringLiteral("sizeRetried"), true);
                send(job, retry);
                return;
            }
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

// Balance: the accountManagement task (operation getDetails) returns the balance in USD.
void RunwareProvider::fetchBalance(BalanceCallback done)
{
    const QJsonObject task{{QStringLiteral("taskType"), QStringLiteral("accountManagement")},
                           {QStringLiteral("taskUUID"), QUuid::createUuid().toString(QUuid::WithoutBraces)},
                           {QStringLiteral("operation"), QStringLiteral("getDetails")}};
    auto req = net::request(QUrl(kUrl), headers(), 30000);
    req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    auto *reply = nam()->post(req, QJsonDocument(QJsonArray{task}).toJson(QJsonDocument::Compact));
    net::onFinished(reply, this, [done](const net::Response &r) {
        const auto d = r.json().value(QStringLiteral("data")).toArray().at(0).toObject();
        if (!r.ok() || !d.contains(QStringLiteral("balance"))) {
            done({{QStringLiteral("error"), r.errorMessage()}});
            return;
        }
        const double balance = d.value(QStringLiteral("balance")).toDouble();
        const double month = d.value(QStringLiteral("usage")).toObject().value(QStringLiteral("last30Days")).toObject()
                                 .value(QStringLiteral("credits")).toDouble();
        done({{QStringLiteral("text"), QStringLiteral("$%1").arg(balance, 0, 'f', 2)},
              {QStringLiteral("amount"), balance},
              {QStringLiteral("low"), balance < 2.0},
              {QStringLiteral("detail"), month > 0 ? tr("$%1 spent in the last 30 days").arg(month, 0, 'f', 2) : QString()}});
    });
}

} // namespace director

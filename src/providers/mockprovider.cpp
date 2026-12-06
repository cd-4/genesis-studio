// SPDX-License-Identifier: MIT
#include "mockprovider.h"

#include "../jobs/job.h"
#include "../media/mediaservice.h"

#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QJsonDocument>
#include <QPainter>
#include <QPainterPath>
#include <QTimer>
#include <QtEndian>

#include <cmath>
#include <numbers>

namespace director {

namespace {

class MockChatStream : public ChatStream
{
public:
    MockChatStream(const QString &reply, const QJsonArray &toolCalls, QObject *parent)
        : ChatStream(parent)
        , m_words(reply.split(QLatin1Char(' ')))
        , m_toolCalls(toolCalls)
    {
        m_timer.setInterval(15);
        connect(&m_timer, &QTimer::timeout, this, [this] {
            if (m_index < m_words.size()) {
                const QString piece = (m_index ? QStringLiteral(" ") : QString()) + m_words[m_index];
                ++m_index;
                m_text += piece;
                emit delta(piece);
                return;
            }
            m_timer.stop();
            QJsonObject msg{{QStringLiteral("role"), QStringLiteral("assistant")}, {QStringLiteral("content"), m_text}};
            if (!m_toolCalls.isEmpty())
                msg.insert(QStringLiteral("tool_calls"), m_toolCalls);
            emit finished(msg);
        });
        m_timer.start();
    }
    void abort() override { m_timer.stop(); }

private:
    QTimer m_timer;
    QStringList m_words;
    QJsonArray m_toolCalls;
    QString m_text;
    int m_index = 0;
};

void drawFigure(QPainter &p, const QRectF &r, int view, const QColor &body, const QColor &cloth)
{
    // A simple mannequin: head, torso, arms, legs. view 0 front, 1 side, 2 back.
    const double cx = r.center().x();
    const double h = r.height();
    const double top = r.top() + h * 0.06;
    const double headR = h * 0.06;
    p.setPen(QPen(QColor(40, 40, 40), 3));
    p.setBrush(body);
    p.drawEllipse(QPointF(cx, top + headR), headR * (view == 1 ? 0.85 : 1.0), headR);
    const double torsoW = view == 1 ? h * 0.09 : h * 0.17;
    p.setBrush(cloth);
    p.drawRoundedRect(QRectF(cx - torsoW / 2, top + headR * 2.2, torsoW, h * 0.32), 12, 12);
    p.setBrush(body);
    if (view != 1) {
        p.drawRoundedRect(QRectF(cx - torsoW / 2 - h * 0.05, top + headR * 2.4, h * 0.04, h * 0.3), 8, 8);
        p.drawRoundedRect(QRectF(cx + torsoW / 2 + h * 0.01, top + headR * 2.4, h * 0.04, h * 0.3), 8, 8);
    } else {
        p.drawRoundedRect(QRectF(cx - h * 0.02, top + headR * 2.4, h * 0.04, h * 0.3), 8, 8);
    }
    p.setBrush(cloth.darker(130));
    const double legTop = top + headR * 2.2 + h * 0.32;
    if (view != 1) {
        p.drawRoundedRect(QRectF(cx - torsoW / 2 + 2, legTop, torsoW * 0.42, h * 0.42), 8, 8);
        p.drawRoundedRect(QRectF(cx + torsoW * 0.08 - 2, legTop, torsoW * 0.42, h * 0.42), 8, 8);
    } else {
        p.drawRoundedRect(QRectF(cx - torsoW * 0.35, legTop, torsoW * 0.7, h * 0.42), 8, 8);
    }
    if (view == 0) { // face marks on the front view
        p.setPen(QPen(QColor(40, 40, 40), 4));
        p.drawPoint(QPointF(cx - headR * 0.35, top + headR * 0.9));
        p.drawPoint(QPointF(cx + headR * 0.35, top + headR * 0.9));
    }
}

QByteArray toneWav(double seconds, double freq)
{
    const int rate = 22050;
    const int samples = int(seconds * rate);
    QByteArray pcm(samples * 2, Qt::Uninitialized);
    for (int i = 0; i < samples; ++i) {
        const double env = std::min(1.0, std::min(i, samples - i) / (rate * 0.05));
        const double s = std::sin(2 * std::numbers::pi * freq * i / rate) * 0.25 * env
                         * (0.6 + 0.4 * std::sin(2 * std::numbers::pi * 3.0 * i / rate));
        qToLittleEndian<qint16>(qint16(s * 32767), pcm.data() + i * 2);
    }
    QByteArray wav;
    auto u32 = [&](quint32 v) { char b[4]; qToLittleEndian(v, b); wav.append(b, 4); };
    auto u16 = [&](quint16 v) { char b[2]; qToLittleEndian(v, b); wav.append(b, 2); };
    wav.append("RIFF"); u32(36 + pcm.size()); wav.append("WAVE");
    wav.append("fmt "); u32(16); u16(1); u16(1); u32(rate); u32(rate * 2); u16(2); u16(16);
    wav.append("data"); u32(pcm.size());
    wav.append(pcm);
    return wav;
}

} // namespace

MockProvider::MockProvider(QNetworkAccessManager *nam, SecretStore *secrets, MediaService *media,
                           QObject *parent)
    : Provider(nam, secrets, parent)
    , m_media(media)
{
}

QString MockProvider::description() const
{
    return tr("Offline stand-in for every capability. Produces placeholder sheets, test-pattern "
              "videos and tones so you can try the whole workflow without API keys or costs.");
}

QList<ModelInfo> MockProvider::builtInModels() const
{
    ModelInfo img{id(), QStringLiteral("mock-image"), QStringLiteral("Mock image"), {Cap::Image, Cap::ImageEdit}, 14, false, {QStringLiteral("16:9"), QStringLiteral("1:1"), QStringLiteral("9:16")}, {}, {}};
    ModelInfo vid{id(), QStringLiteral("mock-video"), QStringLiteral("Mock video"), {Cap::Video, Cap::VideoEdit, Cap::VideoExtend, Cap::MotionRef}, 6, true, {QStringLiteral("16:9"), QStringLiteral("9:16"), QStringLiteral("1:1")}, {4, 6, 8}, {}};
    vid.frames(true, true);
    ModelInfo voice{id(), QStringLiteral("mock-voice"), QStringLiteral("Mock voice"), {Cap::Voice}, 0, false, {}, {}, {}};
    ModelInfo stt{id(), QStringLiteral("mock-stt"), QStringLiteral("Mock transcription"), {Cap::Stt}, 0, false, {}, {}, {}};
    ModelInfo chat{id(), QStringLiteral("mock-chat"), QStringLiteral("Mock chat"), {Cap::Chat}, 0, false, {}, {}, {}};
    return {img, vid, voice, stt, chat};
}

QJsonArray MockProvider::voices() const
{
    return {QJsonObject{{QStringLiteral("id"), QStringLiteral("low")}, {QStringLiteral("name"), QStringLiteral("Low tone")}},
            QJsonObject{{QStringLiteral("id"), QStringLiteral("mid")}, {QStringLiteral("name"), QStringLiteral("Mid tone")}},
            QJsonObject{{QStringLiteral("id"), QStringLiteral("high")}, {QStringLiteral("name"), QStringLiteral("High tone")}}};
}

void MockProvider::start(Job *job)
{
    job->setProgress(0.1, tr("Pretending to think…"));
    later(job, m_delay, [this, job] {
        const QString cap = job->capability();
        if (cap == Cap::Image || cap == Cap::ImageEdit)
            makeImage(job);
        else if (cap == Cap::Video || cap == Cap::VideoEdit || cap == Cap::VideoExtend || cap == Cap::MotionRef)
            makeVideo(job);
        else if (cap == Cap::Voice)
            makeVoice(job);
        else if (cap == Cap::Stt)
            job->succeed({}, {{QStringLiteral("text"), QStringLiteral("Moody 1940s film noir: rain-slicked streets, hard shadows, venetian-blind light, black and white with a single red accent.")}});
        else
            job->fail(tr("The mock provider cannot do \"%1\".").arg(cap));
    });
}

void MockProvider::makeImage(Job *job)
{
    const QString prompt = job->prompt();
    const bool sheet = prompt.contains(QLatin1String("reference sheet"), Qt::CaseInsensitive)
                       || prompt.contains(QLatin1String("turnaround"), Qt::CaseInsensitive);
    QImage img(1536, 864, QImage::Format_RGB32);
    const uint hash = qHash(prompt);
    const QColor accent = QColor::fromHsv(int(hash % 360), 140, 210);
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing);
    if (sheet) {
        img.fill(Qt::white);
        // Start from the first reference (the base sheet) when editing an outfit.
        const auto refs = job->refs();
        if (!refs.isEmpty() && prompt.contains(QLatin1String("Change ONLY the clothing"))) {
            QImage base(refs.first());
            if (!base.isNull())
                p.drawImage(img.rect(), base);
        }
        const QColor skin(236, 200, 170);
        const char *labels[] = {"FRONT", "SIDE", "BACK"};
        for (int v = 0; v < 3; ++v) {
            const QRectF r(v * 512, 40, 512, 800);
            drawFigure(p, r, v, skin, accent);
            p.setPen(QColor(90, 90, 90));
            p.setFont(QFont(QStringLiteral("Sans"), 18, QFont::Bold));
            p.drawText(QRectF(r.left(), 820, 512, 40), Qt::AlignCenter, QLatin1String(labels[v]));
        }
    } else {
        QLinearGradient g(0, 0, 0, img.height());
        g.setColorAt(0, accent.darker(250));
        g.setColorAt(1, accent.darker(120));
        p.fillRect(img.rect(), g);
        p.setPen(Qt::NoPen);
        p.setBrush(accent.darker(300));
        QPainterPath hills;
        hills.moveTo(0, 864);
        for (int x = 0; x <= 1536; x += 64)
            hills.lineTo(x, 600 + 60 * std::sin((x + double(hash % 500)) / 140.0));
        hills.lineTo(1536, 864);
        p.drawPath(hills);
    }
    p.setPen(sheet ? QColor(60, 60, 60) : QColor(255, 255, 255, 220));
    p.setFont(QFont(QStringLiteral("Sans"), 13));
    QString caption = prompt.simplified();
    if (caption.size() > 240)
        caption = caption.left(240) + QStringLiteral("…");
    p.drawText(QRectF(20, 8, 1496, 40), Qt::AlignLeft | Qt::TextWordWrap, QStringLiteral("MOCK · ") + caption.left(120));
    p.end();
    const QString path = job->outputPath(QStringLiteral("png"));
    if (!img.save(path))
        job->fail(tr("Could not write %1").arg(path));
    else
        job->succeed({path});
}

void MockProvider::makeVideo(Job *job)
{
    const QString src = job->refVideo();
    const QString path = job->outputPath(QStringLiteral("mp4"));
    MediaTask *task;
    if (job->capability() == Cap::VideoEdit && QFileInfo::exists(src)) {
        // "Edit": return the input with a tint so the result is visibly different.
        QStringList args{QStringLiteral("-i"), src, QStringLiteral("-vf"), QStringLiteral("hue=h=40:s=1.3")};
        args << MediaService::videoEncoderArgs() << QStringLiteral("-c:a") << QStringLiteral("aac") << path;
        task = m_media->run(args, path, m_media->probe(src).duration);
    } else {
        const double secs = std::clamp(job->params().value(QStringLiteral("duration")).toDouble(4), 1.0, 10.0);
        const QString ar = job->params().value(QStringLiteral("aspectRatio")).toString(QStringLiteral("16:9"));
        const QSize size = ar == QLatin1String("9:16") ? QSize(432, 768) : ar == QLatin1String("1:1") ? QSize(640, 640) : QSize(1024, 576);
        task = m_media->testVideo(path, secs, size.width(), size.height());
    }
    QPointer<Job> guard(job);
    connect(task, &MediaTask::progressChanged, job, [guard](double p) { if (guard) guard->setProgress(0.2 + 0.8 * p, tr("Rendering mock video…")); });
    connect(task, &MediaTask::finished, task, [guard, task, path](bool ok, const QString &err) {
        task->deleteLater();
        if (!guard)
            return;
        if (ok) {
            // Echo what the mock received so tests can check frame control and extension.
            const auto params = guard->params();
            guard->succeed({path}, {{QStringLiteral("firstFrame"), params.value(QStringLiteral("firstFrame"))},
                                    {QStringLiteral("lastFrame"), params.value(QStringLiteral("lastFrame"))},
                                    {QStringLiteral("capability"), guard->capability()}});
        } else {
            guard->fail(err);
        }
    });
}

void MockProvider::makeVoice(Job *job)
{
    const QString text = job->params().value(QStringLiteral("text")).toString(job->prompt());
    const QString voice = job->params().value(QStringLiteral("voiceId")).toString();
    const double freq = voice == QLatin1String("low") ? 160 : voice == QLatin1String("high") ? 420 : 260;
    const double secs = std::clamp(text.split(QLatin1Char(' '), Qt::SkipEmptyParts).size() * 0.35, 0.8, 20.0);
    const QString path = saveOutput(job, toneWav(secs, freq), QStringLiteral("wav"));
    if (path.isEmpty())
        job->fail(tr("Could not write audio"));
    else
        job->succeed({path});
}

ChatStream *MockProvider::chat(const QString &, const QJsonArray &messages, const QJsonArray &)
{
    QString last;
    bool afterTool = false;
    for (qsizetype i = messages.size() - 1; i >= 0; --i) {
        const auto m = messages.at(i).toObject();
        const QString role = m.value(QStringLiteral("role")).toString();
        if (role == QLatin1String("tool")) {
            afterTool = true;
            last = m.value(QStringLiteral("content")).toString();
            break;
        }
        if (role == QLatin1String("user")) {
            last = m.value(QStringLiteral("content")).toString();
            break;
        }
    }
    QJsonArray calls;
    QString reply;
    if (afterTool) {
        reply = tr("Done. The tool returned: %1").arg(last.left(300));
    } else if (last.startsWith(QLatin1String("/tool "))) {
        const QString rest = last.mid(6).trimmed();
        const QString name = rest.section(QLatin1Char(' '), 0, 0);
        const QString args = rest.section(QLatin1Char(' '), 1).trimmed();
        calls.append(QJsonObject{{QStringLiteral("id"), QStringLiteral("mock_call_1")},
                                 {QStringLiteral("type"), QStringLiteral("function")},
                                 {QStringLiteral("function"), QJsonObject{{QStringLiteral("name"), name}, {QStringLiteral("arguments"), args.isEmpty() ? QStringLiteral("{}") : args}}}});
        reply = tr("Calling %1.").arg(name);
    } else {
        reply = tr("(mock) You said: \"%1\". Connect a real chat model in Preferences → Providers for actual help. "
                   "Tip: type /tool create_character {\"name\":\"Bill\",\"description\":\"tall, trench coat\"} to try tools offline.")
                    .arg(last.left(200));
    }
    return new MockChatStream(reply, calls, this);
}

} // namespace director

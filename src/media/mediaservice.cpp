// SPDX-License-Identifier: MIT
#include "mediaservice.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QJsonDocument>
#include <QMutex>
#include <QProcess>
#include <QStandardPaths>
#include <QThread>

#include <algorithm>
#include <cmath>

namespace director {

namespace {

QString findTool(const QString &name)
{
#ifdef Q_OS_WIN
    const QString exe = name + QStringLiteral(".exe");
#else
    const QString exe = name;
#endif
    const QByteArray envDir = qgetenv("DIRECTOR_FFMPEG_DIR");
    QStringList dirs;
    if (!envDir.isEmpty())
        dirs << QString::fromLocal8Bit(envDir);
    if (QCoreApplication::instance()) {
        const QString appDir = QCoreApplication::applicationDirPath();
        dirs << appDir << appDir + QStringLiteral("/ffmpeg");
#ifdef Q_OS_MACOS
        dirs << appDir + QStringLiteral("/../Resources/ffmpeg") << appDir + QStringLiteral("/../Frameworks");
#endif
    }
    for (const QString &d : dirs) {
        const QString p = QDir(d).filePath(exe);
        if (QFileInfo(p).isExecutable())
            return p;
    }
    QString onPath = QStandardPaths::findExecutable(name);
#ifdef Q_OS_MACOS
    if (onPath.isEmpty()) // GUI apps on macOS do not inherit the shell PATH
        onPath = QStandardPaths::findExecutable(name, {QStringLiteral("/opt/homebrew/bin"), QStringLiteral("/usr/local/bin")});
#endif
    return onPath;
}

double parseRate(const QString &r)
{
    const auto parts = r.split(QLatin1Char('/'));
    if (parts.size() == 2 && parts[1].toDouble() != 0)
        return parts[0].toDouble() / parts[1].toDouble();
    return r.toDouble();
}

QString num(double v)
{
    return QString::number(v, 'f', 3);
}

} // namespace

QJsonObject ProbeInfo::toJson() const
{
    return {{QStringLiteral("ok"), ok},
            {QStringLiteral("duration"), duration},
            {QStringLiteral("width"), width},
            {QStringLiteral("height"), height},
            {QStringLiteral("fps"), fps},
            {QStringLiteral("hasAudio"), hasAudio},
            {QStringLiteral("hasVideo"), hasVideo},
            {QStringLiteral("error"), error}};
}

// ------------------------------------------------------------------ MediaTask

MediaTask::MediaTask(const QString &output, QObject *parent)
    : QObject(parent)
    , m_output(output)
{
}

void MediaTask::cancel()
{
    *m_cancel = true;
    if (m_process)
        m_process->kill();
}

void MediaTask::attach(QProcess *process)
{
    m_process = process;
}

void MediaTask::reportProgress(double p)
{
    m_progress = std::clamp(p, 0.0, 1.0);
    emit progressChanged(m_progress);
}

void MediaTask::complete(bool ok, const QString &error)
{
    if (m_done)
        return;
    m_done = true;
    m_ok = ok && !*m_cancel;
    m_error = *m_cancel ? tr("Canceled") : error;
    if (m_ok)
        reportProgress(1);
    emit finished(m_ok, m_error);
}

// ------------------------------------------------------------------ MediaService

MediaService::MediaService(QObject *parent)
    : QObject(parent)
{
}

MediaService::~MediaService()
{
    // Stop and join render threads so they never call back into a destroyed service.
    for (auto &w : m_workers) {
        *w.cancel = true;
        if (w.thread)
            w.thread->wait();
    }
}

QString MediaService::ffmpeg()
{
    static const QString path = findTool(QStringLiteral("ffmpeg"));
    return path;
}

QString MediaService::ffprobe()
{
    static const QString path = findTool(QStringLiteral("ffprobe"));
    return path;
}

QStringList MediaService::videoEncoderArgs()
{
    static QStringList cached;
    static QMutex mutex;
    QMutexLocker lock(&mutex);
    if (!cached.isEmpty())
        return cached;
    QProcess p;
    p.start(ffmpeg(), {QStringLiteral("-hide_banner"), QStringLiteral("-encoders")});
    p.waitForFinished(10000);
    const QString list = QString::fromUtf8(p.readAllStandardOutput());
    auto has = [&](const char *enc) { return list.contains(QLatin1String(" ") + QLatin1String(enc) + QLatin1String(" ")); };
    if (has("libx264"))
        cached = {QStringLiteral("-c:v"), QStringLiteral("libx264"), QStringLiteral("-preset"), QStringLiteral("veryfast"), QStringLiteral("-crf"), QStringLiteral("18")};
    else if (has("libopenh264"))
        cached = {QStringLiteral("-c:v"), QStringLiteral("libopenh264"), QStringLiteral("-b:v"), QStringLiteral("8M")};
    else if (has("h264_videotoolbox"))
        cached = {QStringLiteral("-c:v"), QStringLiteral("h264_videotoolbox"), QStringLiteral("-b:v"), QStringLiteral("8M")};
    else if (has("h264_mf"))
        cached = {QStringLiteral("-c:v"), QStringLiteral("h264_mf"), QStringLiteral("-b:v"), QStringLiteral("8M")};
    else
        cached = {QStringLiteral("-c:v"), QStringLiteral("mpeg4"), QStringLiteral("-q:v"), QStringLiteral("2")};
    cached << QStringLiteral("-pix_fmt") << QStringLiteral("yuv420p") << QStringLiteral("-movflags") << QStringLiteral("+faststart");
    return cached;
}

ProbeInfo MediaService::probe(const QString &path) const
{
    ProbeInfo info;
    if (ffprobe().isEmpty()) {
        info.error = tr("ffprobe not found");
        return info;
    }
    QProcess p;
    p.start(ffprobe(), {QStringLiteral("-v"), QStringLiteral("error"), QStringLiteral("-print_format"),
                        QStringLiteral("json"), QStringLiteral("-show_format"), QStringLiteral("-show_streams"), path});
    if (!p.waitForFinished(20000) || p.exitCode() != 0) {
        info.error = QString::fromUtf8(p.readAllStandardError()).trimmed();
        if (info.error.isEmpty())
            info.error = tr("ffprobe failed");
        return info;
    }
    const auto doc = QJsonDocument::fromJson(p.readAllStandardOutput()).object();
    info.duration = doc.value(QStringLiteral("format")).toObject().value(QStringLiteral("duration")).toString().toDouble();
    for (const auto &sv : doc.value(QStringLiteral("streams")).toArray()) {
        const auto s = sv.toObject();
        const QString type = s.value(QStringLiteral("codec_type")).toString();
        if (type == QLatin1String("video") && !info.hasVideo
            && s.value(QStringLiteral("disposition")).toObject().value(QStringLiteral("attached_pic")).toInt() == 0) {
            info.hasVideo = true;
            info.width = s.value(QStringLiteral("width")).toInt();
            info.height = s.value(QStringLiteral("height")).toInt();
            // Phone videos store rotation as metadata; ffmpeg auto-rotates, so report the
            // displayed size.
            int rotation = s.value(QStringLiteral("tags")).toObject().value(QStringLiteral("rotate")).toString().toInt();
            for (const auto &sd : s.value(QStringLiteral("side_data_list")).toArray())
                if (sd.toObject().contains(QStringLiteral("rotation")))
                    rotation = sd.toObject().value(QStringLiteral("rotation")).toInt();
            if (std::abs(rotation) % 180 == 90)
                std::swap(info.width, info.height);
            info.fps = parseRate(s.value(QStringLiteral("avg_frame_rate")).toString());
            if (info.fps <= 0 || info.fps > 240)
                info.fps = parseRate(s.value(QStringLiteral("r_frame_rate")).toString());
            if (info.duration <= 0)
                info.duration = s.value(QStringLiteral("duration")).toString().toDouble();
        } else if (type == QLatin1String("audio")) {
            info.hasAudio = true;
        }
    }
    if (info.fps <= 0 || info.fps > 240)
        info.fps = 24;
    info.ok = info.hasVideo || info.hasAudio;
    if (!info.ok)
        info.error = tr("No audio or video streams");
    return info;
}

bool MediaService::thumbnail(const QString &video, const QString &outPng, double seconds, int width) const
{
    if (ffmpeg().isEmpty())
        return false;
    QDir().mkpath(QFileInfo(outPng).absolutePath());
    QProcess p;
    p.start(ffmpeg(), {QStringLiteral("-y"), QStringLiteral("-v"), QStringLiteral("error"),
                       QStringLiteral("-ss"), num(seconds), QStringLiteral("-i"), video,
                       QStringLiteral("-frames:v"), QStringLiteral("1"), QStringLiteral("-vf"),
                       width > 0 ? QStringLiteral("scale=%1:-2").arg(width) : QStringLiteral("null"), outPng});
    if (!p.waitForFinished(30000) || p.exitCode() != 0 || !QFileInfo::exists(outPng)) {
        if (seconds > 0) // very short clips: fall back to the first frame
            return thumbnail(video, outPng, 0, width);
        return false;
    }
    return true;
}

MediaTask *MediaService::run(const QStringList &args, const QString &output, double duration)
{
    auto *task = new MediaTask(output, this);
    if (ffmpeg().isEmpty()) {
        QMetaObject::invokeMethod(task, [task] { task->complete(false, tr("ffmpeg was not found. Install it or set DIRECTOR_FFMPEG_DIR.")); }, Qt::QueuedConnection);
        return task;
    }
    if (!output.isEmpty())
        QDir().mkpath(QFileInfo(output).absolutePath());
    auto *p = new QProcess(task);
    task->attach(p);
    QStringList full{QStringLiteral("-y"), QStringLiteral("-hide_banner"), QStringLiteral("-nostats"),
                     QStringLiteral("-progress"), QStringLiteral("pipe:1")};
    full << args;
    auto stderrTail = std::make_shared<QByteArray>();
    connect(p, &QProcess::readyReadStandardOutput, task, [p, task, duration] {
        const auto lines = p->readAllStandardOutput().split('\n');
        for (const auto &l : lines) {
            if (duration > 0 && l.startsWith("out_time_us="))
                task->reportProgress(l.mid(12).toDouble() / 1e6 / duration);
        }
    });
    connect(p, &QProcess::readyReadStandardError, task, [p, stderrTail] {
        *stderrTail += p->readAllStandardError();
        if (stderrTail->size() > 8000)
            *stderrTail = stderrTail->right(4000);
    });
    connect(p, &QProcess::finished, task, [task, stderrTail](int code, QProcess::ExitStatus st) {
        if (st == QProcess::NormalExit && code == 0) {
            task->complete(true, {});
            return;
        }
        QString err = QString::fromUtf8(*stderrTail).trimmed();
        const auto lines = err.split(QLatin1Char('\n'));
        err = lines.mid(std::max<qsizetype>(0, lines.size() - 4)).join(QLatin1Char('\n'));
        task->complete(false, err.isEmpty() ? tr("ffmpeg failed (exit code %1)").arg(code) : err);
    });
    connect(p, &QProcess::errorOccurred, task, [task, p](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart)
            task->complete(false, p->errorString());
    });
    p->start(ffmpeg(), full);
    return task;
}

MediaTask *MediaService::trim(const QString &src, double in, double out, const QString &dst)
{
    QStringList args{QStringLiteral("-ss"), num(in)};
    if (out > in)
        args << QStringLiteral("-to") << num(out);
    args << QStringLiteral("-i") << src;
    args << videoEncoderArgs() << QStringLiteral("-c:a") << QStringLiteral("aac") << dst;
    return run(args, dst, out > in ? out - in : probe(src).duration - in);
}

MediaTask *MediaService::extractFrames(const QString &src, int count, double in, double out, const QString &outDir)
{
    const ProbeInfo info = probe(src);
    const double end = out > in ? out : info.duration;
    const double span = std::max(0.1, end - in);
    count = std::clamp(count, 1, 12);
    QDir().mkpath(outDir);
    const QString pattern = QDir(outDir).filePath(QStringLiteral("frame-%02d.png"));
    QStringList args{QStringLiteral("-ss"), num(in), QStringLiteral("-t"), num(span), QStringLiteral("-i"), src,
                     QStringLiteral("-vf"), QStringLiteral("fps=%1,scale='min(1280,iw)':-2").arg(count / span, 0, 'f', 4),
                     QStringLiteral("-frames:v"), QString::number(count), pattern};
    return run(args, outDir, span);
}

MediaTask *MediaService::renderGraybox(const QString &src, const QList<GrayTrack> &tracks, const QString &dst,
                                       double in, double out)
{
    auto *task = new MediaTask(dst, this);
    const ProbeInfo info = probe(src);
    if (!info.ok || !info.hasVideo) {
        QMetaObject::invokeMethod(task, [task, e = info.error] { task->complete(false, e); }, Qt::QueuedConnection);
        return task;
    }
    QDir().mkpath(QFileInfo(dst).absolutePath());
    const QString ff = ffmpeg();
    const QStringList enc = videoEncoderArgs();
    auto cancel = task->cancelFlag();
    QPointer<MediaTask> guard(task);
    MediaService *self = this;

    // Masks are drawn with QPainter in a worker thread and piped into ffmpeg as raw RGBA,
    // which ffmpeg overlays on the source. Exact for any shape and any keyframe curve.
    QThread *thread = QThread::create([=] {
        const int w = info.width, h = info.height;
        const double fps = info.fps;
        const double from = std::clamp(in, 0.0, info.duration);
        const double to = out > from && out < info.duration ? out : info.duration;
        const bool section = from > 0 || to < info.duration;
        const int frames = std::max(1, int(std::ceil((to - from) * fps)));
        QProcess p;
        QStringList args{QStringLiteral("-y"), QStringLiteral("-hide_banner"), QStringLiteral("-v"), QStringLiteral("error")};
        if (section)
            args << QStringLiteral("-ss") << num(from) << QStringLiteral("-t") << num(to - from);
        args << QStringList{QStringLiteral("-i"), src,
                         QStringLiteral("-f"), QStringLiteral("rawvideo"), QStringLiteral("-pix_fmt"), QStringLiteral("rgba"),
                         QStringLiteral("-s"), QStringLiteral("%1x%2").arg(w).arg(h),
                         QStringLiteral("-r"), QString::number(fps, 'f', 6), QStringLiteral("-i"), QStringLiteral("pipe:0"),
                         QStringLiteral("-filter_complex"), QStringLiteral("[0:v][1:v]overlay=eof_action=repeat:format=auto,scale=trunc(iw/2)*2:trunc(ih/2)*2[v]"),
                         QStringLiteral("-map"), QStringLiteral("[v]"), QStringLiteral("-map"), QStringLiteral("0:a?")};
        args << enc << QStringLiteral("-c:a") << QStringLiteral("aac") << QStringLiteral("-shortest") << dst;
        p.start(ff, args);
        QString error;
        if (!p.waitForStarted(10000)) {
            error = p.errorString();
        } else {
            for (int i = 0; i < frames && !*cancel; ++i) {
                const QImage mask = Graybox::renderMask(tracks, from + i / fps, QSize(w, h));
                p.write(reinterpret_cast<const char *>(mask.constBits()), mask.sizeInBytes());
                while (p.bytesToWrite() > 0 && p.state() == QProcess::Running)
                    p.waitForBytesWritten(1000);
                if (p.state() != QProcess::Running)
                    break;
                // Post to the service (it joins this thread before it is destroyed); the task
                // pointer is only dereferenced on the main thread.
                if (i % 5 == 0)
                    QMetaObject::invokeMethod(self, [guard, i, frames] { if (guard) guard->reportProgress(double(i) / frames); }, Qt::QueuedConnection);
            }
            p.closeWriteChannel();
            if (*cancel)
                p.kill();
            p.waitForFinished(-1);
            if (p.exitStatus() != QProcess::NormalExit || p.exitCode() != 0)
                error = QString::fromUtf8(p.readAllStandardError()).trimmed().right(600);
            if (error.isEmpty() && (p.exitStatus() != QProcess::NormalExit || p.exitCode() != 0))
                error = QStringLiteral("ffmpeg failed");
        }
        QMetaObject::invokeMethod(self, [guard, error] { if (guard) guard->complete(error.isEmpty(), error); }, Qt::QueuedConnection);
    });
    connect(thread, &QThread::finished, thread, &QObject::deleteLater);
    m_workers.removeIf([](const Worker &w) { return w.thread.isNull(); });
    m_workers.append({thread, cancel});
    thread->start();
    return task;
}

MediaTask *MediaService::exportTimeline(const QJsonArray &clips, const QJsonArray &voice, const QString &dst,
                                        int width, int height, int fps)
{
    QStringList args;
    QString graph;
    QString concatInputs;
    double total = 0;
    int n = 0;
    for (const auto &cv : clips) {
        const auto c = cv.toObject();
        const QString path = c.value(QStringLiteral("path")).toString();
        const ProbeInfo info = probe(path);
        if (!info.ok || !info.hasVideo)
            continue;
        const double in = std::max(0.0, c.value(QStringLiteral("in")).toDouble());
        double out = c.value(QStringLiteral("out")).toDouble(-1);
        if (out <= in || out > info.duration)
            out = info.duration;
        const double dur = out - in;
        args << QStringLiteral("-ss") << num(in) << QStringLiteral("-t") << num(dur) << QStringLiteral("-i") << path;
        graph += QStringLiteral("[%1:v]scale=%2:%3:force_original_aspect_ratio=decrease,pad=%2:%3:(ow-iw)/2:(oh-ih)/2,setsar=1,fps=%4,format=yuv420p[v%1];")
                     .arg(n).arg(width).arg(height).arg(fps);
        if (info.hasAudio)
            graph += QStringLiteral("[%1:a]aresample=48000,aformat=channel_layouts=stereo,apad,atrim=duration=%2[a%1];").arg(n).arg(num(dur));
        else
            graph += QStringLiteral("anullsrc=r=48000:cl=stereo,atrim=duration=%2[a%1];").arg(n).arg(num(dur));
        concatInputs += QStringLiteral("[v%1][a%1]").arg(n);
        total += dur;
        ++n;
    }
    if (n == 0) {
        auto *task = new MediaTask(dst, this);
        QMetaObject::invokeMethod(task, [task] { task->complete(false, tr("Nothing to export: no scene has a playable take.")); }, Qt::QueuedConnection);
        return task;
    }
    graph += concatInputs + QStringLiteral("concat=n=%1:v=1:a=1[v][a0mix]").arg(n);
    QString mixInputs = QStringLiteral("[a0mix]");
    int voices = 0;
    for (const auto &vv : voice) {
        const auto v = vv.toObject();
        const QString path = v.value(QStringLiteral("path")).toString();
        if (!QFileInfo::exists(path))
            continue;
        const int input = n + voices;
        args << QStringLiteral("-i") << path;
        const qint64 ms = qint64(std::max(0.0, v.value(QStringLiteral("start")).toDouble()) * 1000);
        graph += QStringLiteral(";[%1:a]aresample=48000,aformat=channel_layouts=stereo,adelay=%2|%2[vo%3]").arg(input).arg(ms).arg(voices);
        mixInputs += QStringLiteral("[vo%1]").arg(voices);
        ++voices;
    }
    if (voices > 0)
        graph += QStringLiteral(";%1amix=inputs=%2:duration=first:normalize=0[a]").arg(mixInputs).arg(voices + 1);
    else
        graph += QStringLiteral(";[a0mix]anull[a]");
    args << QStringLiteral("-filter_complex") << graph << QStringLiteral("-map") << QStringLiteral("[v]")
         << QStringLiteral("-map") << QStringLiteral("[a]");
    args << videoEncoderArgs() << QStringLiteral("-c:a") << QStringLiteral("aac") << QStringLiteral("-b:a") << QStringLiteral("192k") << dst;
    return run(args, dst, total);
}

MediaTask *MediaService::stitchSections(const QString &original, QList<Replacement> parts, const QString &dst)
{
    const ProbeInfo o = probe(original);
    QList<ProbeInfo> segs;
    QString err = !o.ok || !o.hasVideo ? (o.error.isEmpty() ? tr("Unreadable video: %1").arg(original) : o.error) : QString();
    for (const auto &r : parts) {
        segs << probe(r.segment);
        if (err.isEmpty() && (!segs.last().ok || !segs.last().hasVideo))
            err = segs.last().error.isEmpty() ? tr("Unreadable video: %1").arg(r.segment) : segs.last().error;
    }
    if (!err.isEmpty() || parts.isEmpty()) {
        auto *task = new MediaTask(dst, this);
        if (err.isEmpty())
            err = tr("Nothing to stitch.");
        QMetaObject::invokeMethod(task, [task, err] { task->complete(false, err); }, Qt::QueuedConnection);
        return task;
    }
    const int w = o.width / 2 * 2, h = o.height / 2 * 2;
    const double fps = o.fps > 0 ? o.fps : 24;
    for (auto &r : parts) {
        r.in = std::clamp(r.in, 0.0, o.duration);
        if (r.out <= r.in || r.out > o.duration)
            r.out = o.duration;
    }
    // Sort the replacements (keeping each with its probe) by start time.
    QList<int> order;
    for (int i = 0; i < parts.size(); ++i)
        order << i;
    std::sort(order.begin(), order.end(), [&](int x, int y) { return parts[x].in < parts[y].in; });

    QStringList args;
    QString graph, concat;
    int inputs = 0, n = 0;
    double total = 0;
    const auto video = [&](int input) {
        return QStringLiteral("[%1:v]scale=%2:%3:force_original_aspect_ratio=decrease,pad=%2:%3:(ow-iw)/2:(oh-ih)/2,"
                              "setsar=1,fps=%4,format=yuv420p,setpts=PTS-STARTPTS[v%5];")
            .arg(input).arg(w).arg(h).arg(num(fps)).arg(n);
    };
    const auto audio = [&](int input, double dur) {
        if (input < 0)
            return QStringLiteral("anullsrc=r=48000:cl=stereo,atrim=duration=%1[a%2];").arg(num(dur)).arg(n);
        return QStringLiteral("[%1:a]aresample=48000,aformat=channel_layouts=stereo,apad,atrim=duration=%2,asetpts=PTS-STARTPTS[a%3];")
            .arg(input).arg(num(dur)).arg(n);
    };
    const auto addPart = [&](const QString &v, const QString &a, double dur) {
        graph += v + a;
        concat += QStringLiteral("[v%1][a%1]").arg(n);
        total += dur;
        ++n;
    };
    const auto addOriginal = [&](double from, double to) {
        if (to - from < 0.02)
            return;
        args << QStringLiteral("-ss") << num(from) << QStringLiteral("-t") << num(to - from) << QStringLiteral("-i") << original;
        const int i = inputs++;
        addPart(video(i), audio(o.hasAudio ? i : -1, to - from), to - from);
    };

    double at = 0;
    for (int idx : order) {
        const auto &r = parts[idx];
        const ProbeInfo &seg = segs[idx];
        if (r.in < at - 0.02)
            continue; // overlaps the previous replacement
        addOriginal(at, r.in);
        // A replacement longer than its section (e.g. a model's minimum length) is cut to fit.
        const double length = std::min(seg.duration, r.out - r.in > 0.05 ? r.out - r.in : seg.duration);
        if (length < seg.duration - 0.05)
            args << QStringLiteral("-t") << num(length);
        args << QStringLiteral("-i") << r.segment;
        const int si = inputs++;
        int audioInput = -1;
        if (seg.hasAudio) {
            audioInput = si;
        } else if (o.hasAudio) {
            args << QStringLiteral("-ss") << num(r.in) << QStringLiteral("-t") << num(length) << QStringLiteral("-i") << original;
            audioInput = inputs++;
        }
        addPart(video(si), audio(audioInput, length), length);
        at = r.out;
    }
    addOriginal(at, o.duration);

    graph += concat + QStringLiteral("concat=n=%1:v=1:a=1[v][a]").arg(n);
    args << QStringLiteral("-filter_complex") << graph << QStringLiteral("-map") << QStringLiteral("[v]")
         << QStringLiteral("-map") << QStringLiteral("[a]");
    args << videoEncoderArgs() << QStringLiteral("-c:a") << QStringLiteral("aac") << QStringLiteral("-b:a") << QStringLiteral("192k") << dst;
    return run(args, dst, total);
}

MediaTask *MediaService::testVideo(const QString &dst, double seconds, int width, int height)
{
    QStringList args{QStringLiteral("-f"), QStringLiteral("lavfi"), QStringLiteral("-i"),
                     QStringLiteral("testsrc2=size=%1x%2:rate=24:duration=%3").arg(width).arg(height).arg(num(seconds)),
                     QStringLiteral("-f"), QStringLiteral("lavfi"), QStringLiteral("-i"),
                     QStringLiteral("sine=frequency=330:sample_rate=48000:duration=%1").arg(num(seconds))};
    args << videoEncoderArgs() << QStringLiteral("-c:a") << QStringLiteral("aac") << QStringLiteral("-shortest") << dst;
    return run(args, dst, seconds);
}

MediaTask *MediaService::convertAudio(const QString &src, const QString &dst)
{
    return run({QStringLiteral("-i"), src, QStringLiteral("-vn"), dst}, dst, probe(src).duration);
}

} // namespace director

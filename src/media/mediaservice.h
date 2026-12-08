// SPDX-License-Identifier: MIT
#pragma once

#include "graybox.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QObject>
#include <QPointer>
#include <QThread>
#include <QStringList>
#include <atomic>
#include <memory>

#include <QProcess>
class QThread;

namespace director {

struct ProbeInfo
{
    bool ok = false;
    double duration = 0;
    int width = 0;
    int height = 0;
    double fps = 0;
    bool hasAudio = false;
    bool hasVideo = false;
    QString error;
    QJsonObject toJson() const;
};

// A running ffmpeg operation.
class MediaTask : public QObject
{
    Q_OBJECT
public:
    explicit MediaTask(const QString &output, QObject *parent = nullptr);
    QString output() const { return m_output; }
    bool isDone() const { return m_done; }
    bool succeeded() const { return m_ok; }
    QString error() const { return m_error; }
    double progress() const { return m_progress; }
    void cancel();

    // Used by MediaService.
    void attach(QProcess *process);
    void reportProgress(double p);
    void complete(bool ok, const QString &error);
    std::shared_ptr<std::atomic_bool> cancelFlag() const { return m_cancel; }

signals:
    void progressChanged(double progress);
    void finished(bool ok, const QString &error);

private:
    QString m_output;
    QPointer<QProcess> m_process;
    std::shared_ptr<std::atomic_bool> m_cancel = std::make_shared<std::atomic_bool>(false);
    double m_progress = 0;
    bool m_done = false;
    bool m_ok = false;
    QString m_error;
};

// Video plumbing on top of the ffmpeg/ffprobe executables. Director looks for them in
// $DIRECTOR_FFMPEG_DIR, next to the Director executable (bundled builds), then on PATH.
class MediaService : public QObject
{
    Q_OBJECT
public:
    explicit MediaService(QObject *parent = nullptr);
    ~MediaService() override;

    static QString ffmpeg();
    static QString ffprobe();
    static bool available() { return !ffmpeg().isEmpty() && !ffprobe().isEmpty(); }
    // H.264 encoder args available in this ffmpeg build (libx264, platform encoders, or mpeg4).
    static QStringList videoEncoderArgs();

    ProbeInfo probe(const QString &path) const;
    // Writes a PNG of the frame at `seconds`. Synchronous; returns false on failure.
    bool thumbnail(const QString &video, const QString &outPng, double seconds = 0.5,
                   int width = 480) const;

    // Raw ffmpeg run. `duration` (seconds of output) enables progress reporting.
    MediaTask *run(const QStringList &args, const QString &output, double duration = 0);

    MediaTask *trim(const QString &src, double in, double out, const QString &dst);
    // Extracts `count` evenly spaced frames to outDir/frame-01.png ... (pose references).
    MediaTask *extractFrames(const QString &src, int count, double in, double out, const QString &outDir);
    // Burns the graybox tracks into a copy of `src`. With a section (out > in) only that part of
    // `src` is rendered; track times stay in `src`'s time.
    MediaTask *renderGraybox(const QString &src, const QList<GrayTrack> &tracks, const QString &dst,
                             double in = 0, double out = -1);
    // `original` with sections replaced by other clips (scaled to fit). Each replacement keeps its
    // own audio, or the original's audio for that stretch if it has none. Sections must not overlap.
    struct Replacement
    {
        double in = 0;
        double out = -1; // < 0: the end
        QString segment;
    };
    MediaTask *stitchSections(const QString &original, QList<Replacement> parts, const QString &dst);
    // Clips: [{path, in, out}], voice: [{path, start}] seconds. Normalizes size/fps and mixes audio.
    MediaTask *exportTimeline(const QJsonArray &clips, const QJsonArray &voice, const QString &dst,
                              int width = 1280, int height = 720, int fps = 24);
    // A labeled test-pattern video (used by the mock provider and tests).
    MediaTask *testVideo(const QString &dst, double seconds, int width, int height);
    // Wraps an audio file into a still-image-free mp3/wav conversion.
    MediaTask *convertAudio(const QString &src, const QString &dst);

private:
    struct Worker
    {
        QPointer<QThread> thread;
        std::shared_ptr<std::atomic_bool> cancel;
    };
    QList<Worker> m_workers;
};

} // namespace director

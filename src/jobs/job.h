// SPDX-License-Identifier: MIT
#pragma once

#include <QJsonObject>
#include <QObject>
#include <QStringList>

namespace director {

// One generation request in flight. Providers fill in progress, state (for resuming after a
// restart) and outputs; the JobQueue persists it; the app applies the result to its `target`.
//
// request: {
//   capability, prompt, refs: [abs paths], refVideo: abs path, refVideoRole,
//   params: { aspectRatio, duration, resolution, voiceId, text, audioFile, ... },
//   messages (chat only)
// }
class Job : public QObject
{
    Q_OBJECT
public:
    enum class Status { Queued, Running, Succeeded, Failed, Canceled };
    Q_ENUM(Status)

    explicit Job(QObject *parent = nullptr);

    QString id;
    QString provider;
    QString model;
    QString label; // shown in the jobs panel, e.g. "Sheet: Bill"
    QJsonObject request;
    QJsonObject target; // what the app does with the result
    QJsonObject state;  // provider-private, persisted, used by resume()
    QString outputDir;  // absolute; providers write downloaded files here
    QString createdAt;
    QString finishedAt;

    Status status() const { return m_status; }
    QString statusText() const;
    double progress() const { return m_progress; } // 0..1, or -1 if unknown
    QString error() const { return m_error; }
    QStringList outputs() const { return m_outputs; } // absolute paths
    QJsonObject result() const { return m_result; }   // e.g. {"text": "..."} for speech-to-text
    QString message() const { return m_message; }     // latest status line from the provider
    bool isActive() const { return m_status == Status::Queued || m_status == Status::Running; }

    QString capability() const { return request.value(QStringLiteral("capability")).toString(); }
    QString prompt() const { return request.value(QStringLiteral("prompt")).toString(); }
    QStringList refs() const;
    QString refVideo() const { return request.value(QStringLiteral("refVideo")).toString(); }
    QJsonObject params() const { return request.value(QStringLiteral("params")).toObject(); }

    void setRunning(const QString &message = {});
    void setProgress(double p, const QString &message = {});
    void setState(const QJsonObject &s);
    void succeed(const QStringList &outputs, const QJsonObject &result = {});
    void fail(const QString &error);
    void cancel();

    // Unique path inside outputDir for a downloaded result.
    QString outputPath(const QString &ext) const;

    QJsonObject toJson() const;
    static Job *fromJson(const QJsonObject &o, QObject *parent = nullptr);

signals:
    void changed();
    void finished(); // succeeded, failed or canceled

private:
    Status m_status = Status::Queued;
    double m_progress = -1;
    QString m_error;
    QString m_message;
    QStringList m_outputs;
    QJsonObject m_result;
};

} // namespace director

// SPDX-License-Identifier: MIT
#include "job.h"

#include "../core/jsonio.h"

#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QUuid>

namespace director {

namespace {
QString statusName(Job::Status s)
{
    switch (s) {
    case Job::Status::Queued: return QStringLiteral("queued");
    case Job::Status::Running: return QStringLiteral("running");
    case Job::Status::Succeeded: return QStringLiteral("succeeded");
    case Job::Status::Failed: return QStringLiteral("failed");
    case Job::Status::Canceled: return QStringLiteral("canceled");
    }
    return {};
}

Job::Status statusFromName(const QString &s)
{
    if (s == QLatin1String("running")) return Job::Status::Running;
    if (s == QLatin1String("succeeded")) return Job::Status::Succeeded;
    if (s == QLatin1String("failed")) return Job::Status::Failed;
    if (s == QLatin1String("canceled")) return Job::Status::Canceled;
    return Job::Status::Queued;
}
} // namespace

Job::Job(QObject *parent)
    : QObject(parent)
    , id(QUuid::createUuid().toString(QUuid::WithoutBraces).left(8))
    , createdAt(nowIso())
{
}

QString Job::statusText() const
{
    return statusName(m_status);
}

QStringList Job::refs() const
{
    return toStringList(request.value(QStringLiteral("refs")).toArray());
}

void Job::setRunning(const QString &message)
{
    if (!isActive())
        return;
    m_status = Status::Running;
    if (!message.isEmpty())
        m_message = message;
    emit changed();
}

void Job::setProgress(double p, const QString &message)
{
    if (!isActive())
        return;
    m_status = Status::Running;
    m_progress = p;
    if (!message.isEmpty())
        m_message = message;
    emit changed();
}

void Job::setState(const QJsonObject &s)
{
    state = s;
    emit changed();
}

void Job::succeed(const QStringList &outputs, const QJsonObject &result)
{
    if (!isActive())
        return;
    m_status = Status::Succeeded;
    m_outputs = outputs;
    m_result = result;
    m_progress = 1;
    m_message.clear();
    finishedAt = nowIso();
    emit changed();
    emit finished();
}

void Job::fail(const QString &error)
{
    if (!isActive())
        return;
    m_status = Status::Failed;
    m_error = error;
    finishedAt = nowIso();
    emit changed();
    emit finished();
}

void Job::cancel()
{
    if (!isActive())
        return;
    m_status = Status::Canceled;
    finishedAt = nowIso();
    emit changed();
    emit finished();
}

QString Job::outputPath(const QString &ext) const
{
    QDir().mkpath(outputDir);
    const QString clean = ext.startsWith(QLatin1Char('.')) ? ext.mid(1) : ext;
    QString path = QDir(outputDir).filePath(QStringLiteral("%1.%2").arg(id, clean));
    for (int i = 2; QFileInfo::exists(path); ++i)
        path = QDir(outputDir).filePath(QStringLiteral("%1-%2.%3").arg(id).arg(i).arg(clean));
    return path;
}

QJsonObject Job::toJson() const
{
    return {{QStringLiteral("id"), id},
            {QStringLiteral("provider"), provider},
            {QStringLiteral("model"), model},
            {QStringLiteral("label"), label},
            {QStringLiteral("request"), request},
            {QStringLiteral("target"), target},
            {QStringLiteral("state"), state},
            {QStringLiteral("outputDir"), outputDir},
            {QStringLiteral("createdAt"), createdAt},
            {QStringLiteral("finishedAt"), finishedAt},
            {QStringLiteral("status"), statusName(m_status)},
            {QStringLiteral("progress"), m_progress},
            {QStringLiteral("error"), m_error},
            {QStringLiteral("message"), m_message},
            {QStringLiteral("outputs"), toJsonArray(m_outputs)},
            {QStringLiteral("result"), m_result}};
}

Job *Job::fromJson(const QJsonObject &o, QObject *parent)
{
    auto *j = new Job(parent);
    j->id = o.value(QStringLiteral("id")).toString(j->id);
    j->provider = o.value(QStringLiteral("provider")).toString();
    j->model = o.value(QStringLiteral("model")).toString();
    j->label = o.value(QStringLiteral("label")).toString();
    j->request = o.value(QStringLiteral("request")).toObject();
    j->target = o.value(QStringLiteral("target")).toObject();
    j->state = o.value(QStringLiteral("state")).toObject();
    j->outputDir = o.value(QStringLiteral("outputDir")).toString();
    j->createdAt = o.value(QStringLiteral("createdAt")).toString(j->createdAt);
    j->finishedAt = o.value(QStringLiteral("finishedAt")).toString();
    j->m_status = statusFromName(o.value(QStringLiteral("status")).toString());
    j->m_progress = o.value(QStringLiteral("progress")).toDouble(-1);
    j->m_error = o.value(QStringLiteral("error")).toString();
    j->m_message = o.value(QStringLiteral("message")).toString();
    j->m_outputs = toStringList(o.value(QStringLiteral("outputs")).toArray());
    j->m_result = o.value(QStringLiteral("result")).toObject();
    return j;
}

} // namespace director

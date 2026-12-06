// SPDX-License-Identifier: MIT
#include "jobqueue.h"

#include "../core/jsonio.h"
#include "../providers/provider.h"
#include "../providers/providerregistry.h"

#include <QDir>
#include <QJsonArray>
#include <QTimer>

namespace director {

namespace {
constexpr int kKeepFinished = 200;
}

JobQueue::JobQueue(ProviderRegistry *registry, QObject *parent)
    : QObject(parent)
    , m_registry(registry)
{
    m_saveTimer.setSingleShot(true);
    m_saveTimer.setInterval(250);
    connect(&m_saveTimer, &QTimer::timeout, this, &JobQueue::save);
}

JobQueue::~JobQueue()
{
    if (m_saveTimer.isActive())
        save();
}

void JobQueue::setStore(const QString &jobsFile, const QString &outputRoot)
{
    if (m_saveTimer.isActive())
        save();
    clear();
    m_file = jobsFile;
    m_outputRoot = outputRoot;
    if (m_file.isEmpty())
        return;
    const auto obj = readJsonObject(m_file);
    QList<Job *> toResume;
    for (const auto &v : obj.value(QStringLiteral("jobs")).toArray()) {
        Job *j = Job::fromJson(v.toObject(), this);
        // Never trust paths from disk: rebuild the output folder from a sanitized id.
        QString safeId;
        for (const QChar c : j->id)
            if (c.isLetterOrNumber() || c == QLatin1Char('-') || c == QLatin1Char('_'))
                safeId += c;
        if (safeId.isEmpty())
            safeId = QStringLiteral("job");
        j->id = safeId;
        j->outputDir = QDir(m_outputRoot).filePath(safeId);
        adopt(j);
        if (j->isActive())
            toResume << j;
    }
    emit jobsChanged();
    for (Job *j : toResume) {
        auto *p = m_registry->provider(j->provider);
        if (!p) {
            j->fail(tr("Provider %1 is no longer available.").arg(j->provider));
            continue;
        }
        j->setRunning(tr("Resuming…"));
        QTimer::singleShot(0, j, [p, j] { p->resume(j); });
    }
}

void JobQueue::clear()
{
    const auto jobs = m_jobs;
    m_jobs.clear();
    for (Job *j : jobs) {
        j->disconnect(this);
        j->deleteLater();
    }
    emit jobsChanged();
}

void JobQueue::adopt(Job *job)
{
    job->setParent(this);
    m_jobs.prepend(job);
    connect(job, &Job::changed, this, [this] {
        scheduleSave();
        emit jobsChanged();
    });
    connect(job, &Job::finished, this, [this, job] {
        save();
        emit jobFinished(job);
    });
}

QString JobQueue::submit(Job *job)
{
    if (job->outputDir.isEmpty())
        job->outputDir = QDir(m_outputRoot.isEmpty() ? QDir::tempPath() : m_outputRoot).filePath(job->id);
    adopt(job);
    // Trim old finished jobs.
    int finished = 0;
    for (int i = 0; i < m_jobs.size(); ++i) {
        if (!m_jobs[i]->isActive() && ++finished > kKeepFinished) {
            m_jobs.takeAt(i--)->deleteLater();
        }
    }
    emit jobsChanged();
    auto *p = m_registry->provider(job->provider);
    if (!p) {
        job->fail(tr("Unknown provider \"%1\". Pick a model in Preferences.").arg(job->provider));
        return job->id;
    }
    job->setRunning(tr("Starting…"));
    scheduleSave();
    QTimer::singleShot(0, job, [p, job] { p->start(job); });
    return job->id;
}

Job *JobQueue::job(const QString &id) const
{
    for (Job *j : m_jobs)
        if (j->id == id)
            return j;
    return nullptr;
}

int JobQueue::activeCount() const
{
    return int(std::count_if(m_jobs.cbegin(), m_jobs.cend(), [](Job *j) { return j->isActive(); }));
}

void JobQueue::cancel(const QString &id)
{
    Job *j = job(id);
    if (!j || !j->isActive())
        return;
    if (auto *p = m_registry->provider(j->provider))
        p->cancel(j);
    else
        j->cancel();
}

QString JobQueue::retry(const QString &id)
{
    Job *old = job(id);
    if (!old || old->isActive())
        return {};
    auto *j = new Job();
    j->provider = old->provider;
    j->model = old->model;
    j->label = old->label;
    j->request = old->request;
    j->target = old->target;
    return submit(j);
}

void JobQueue::remove(const QString &id)
{
    for (int i = 0; i < m_jobs.size(); ++i) {
        if (m_jobs[i]->id == id) {
            if (m_jobs[i]->isActive())
                cancel(id);
            Job *j = m_jobs.takeAt(i);
            j->disconnect(this);
            j->deleteLater();
            scheduleSave();
            emit jobsChanged();
            return;
        }
    }
}

void JobQueue::clearFinished()
{
    for (int i = 0; i < m_jobs.size(); ++i) {
        if (!m_jobs[i]->isActive()) {
            Job *j = m_jobs.takeAt(i--);
            j->disconnect(this);
            j->deleteLater();
        }
    }
    scheduleSave();
    emit jobsChanged();
}

void JobQueue::scheduleSave()
{
    if (!m_file.isEmpty())
        m_saveTimer.start();
}

void JobQueue::save()
{
    m_saveTimer.stop();
    if (m_file.isEmpty())
        return;
    QJsonArray arr;
    for (auto it = m_jobs.crbegin(); it != m_jobs.crend(); ++it)
        arr.append((*it)->toJson());
    writeJsonObject(m_file, {{QStringLiteral("jobs"), arr}});
}

} // namespace director

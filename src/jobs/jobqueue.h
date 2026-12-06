// SPDX-License-Identifier: MIT
#pragma once

#include "job.h"

#include <QList>
#include <QObject>
#include <QTimer>

namespace director {

class ProviderRegistry;

// Runs jobs through their providers and persists them (to .director/jobs.json in the project)
// so long video generations survive an app restart: active jobs are resumed on load.
class JobQueue : public QObject
{
    Q_OBJECT
public:
    explicit JobQueue(ProviderRegistry *registry, QObject *parent = nullptr);
    ~JobQueue() override;

    // Persist file and default output directory. Empty path = in-memory only. Resumes active jobs.
    void setStore(const QString &jobsFile, const QString &outputRoot);
    void clear();

    // Takes ownership. Returns the job id.
    QString submit(Job *job);
    Job *job(const QString &id) const;
    QList<Job *> jobs() const { return m_jobs; }
    int activeCount() const;

    void cancel(const QString &id);
    QString retry(const QString &id);
    void remove(const QString &id);
    void clearFinished();

signals:
    void jobsChanged();
    void jobFinished(director::Job *job);

private:
    void adopt(Job *job);
    void scheduleSave();
    void save();

    ProviderRegistry *m_registry;
    QList<Job *> m_jobs;
    QString m_file;
    QString m_outputRoot;
    QTimer m_saveTimer;
};

} // namespace director

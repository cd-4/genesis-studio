// SPDX-License-Identifier: MIT
#pragma once

#include "provider.h"

namespace director {

// Runware (runware.ai): one key, many image, video and speech models through a task API.
//   POST https://api.runware.ai/v1  [ {taskType, taskUUID, ...} ]
// Images are synchronous; video runs asynchronously and is polled with getResponse.
// Video supports first/last frames (inputs.frameImages) and extending (inputs.video).
class RunwareProvider : public Provider
{
    Q_OBJECT
public:
    using Provider::Provider;

    QString id() const override { return QStringLiteral("runware"); }
    QString name() const override { return QStringLiteral("Runware"); }
    QString description() const override;
    QString keyUrl() const override { return QStringLiteral("https://my.runware.ai/keys"); }
    QList<ModelInfo> builtInModels() const override;

    void start(Job *job) override;
    void resume(Job *job) override;

    // Exposed for tests: the task JSON for a job.
    QJsonObject buildTask(Job *job, const QString &taskUuid) const;

private:
    net::Headers headers() const;
    void send(Job *job, const QJsonObject &task);
    void poll(Job *job);
    // Handles one data/errors response for the job's task; returns true when finished.
    bool handle(Job *job, const QJsonObject &response);
};

} // namespace director

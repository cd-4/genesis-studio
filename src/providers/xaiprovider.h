// SPDX-License-Identifier: MIT
#pragma once

#include "provider.h"

namespace director {

// xAI: Grok chat, Grok Imagine images (generation + edits with up to 5 inputs) and
// Grok Imagine video (generation with reference images, and editing of an input video).
class XaiProvider : public Provider
{
    Q_OBJECT
public:
    using Provider::Provider;

    QString id() const override { return QStringLiteral("xai"); }
    QString name() const override { return QStringLiteral("xAI Grok"); }
    QString description() const override;
    QString keyUrl() const override { return QStringLiteral("https://console.x.ai"); }
    QList<ModelInfo> builtInModels() const override;

    void start(Job *job) override;
    void resume(Job *job) override;
    ChatStream *chat(const QString &model, const QJsonArray &messages, const QJsonArray &tools) override;

private:
    net::Headers headers() const;
    void startImage(Job *job);
    void startVideo(Job *job);
    void poll(Job *job);
};

} // namespace director

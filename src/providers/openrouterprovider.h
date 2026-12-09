// SPDX-License-Identifier: MIT
#pragma once

#include "provider.h"

namespace director {

// OpenRouter: one key for hundreds of chat models, image models (via chat completions with
// image output) and video models (/api/v1/videos, asynchronous).
class OpenRouterProvider : public Provider
{
    Q_OBJECT
public:
    using Provider::Provider;

    QString id() const override { return QStringLiteral("openrouter"); }
    QString name() const override { return QStringLiteral("OpenRouter"); }
    QString description() const override;
    QString keyUrl() const override { return QStringLiteral("https://openrouter.ai/keys"); }
    QList<ModelInfo> builtInModels() const override;
    void refreshModels() override;
    bool reportsBalance() const override { return true; }
    void fetchBalance(BalanceCallback done) override;

    void start(Job *job) override;
    void resume(Job *job) override;
    ChatStream *chat(const QString &model, const QJsonArray &messages, const QJsonArray &tools) override;

private:
    net::Headers headers() const;
    void startImage(Job *job);
    void startVideo(Job *job);
    void pollVideo(Job *job);
};

} // namespace director

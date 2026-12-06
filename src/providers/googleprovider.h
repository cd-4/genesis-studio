// SPDX-License-Identifier: MIT
#pragma once

#include "provider.h"

namespace director {

// Google Gemini API (AI Studio key):
//   chat   - OpenAI-compatible endpoint (/v1beta/openai/chat/completions)
//   image  - Gemini image models ("Nano Banana") via generateContent, up to 14 reference images
//   video  - Gemini Omni via the Interactions API: text/images -> video, and video editing
//            (input video up to 15 s), which is what graybox edits and performances use
class GoogleProvider : public Provider
{
    Q_OBJECT
public:
    using Provider::Provider;

    QString id() const override { return QStringLiteral("google"); }
    QString name() const override { return QStringLiteral("Google Gemini"); }
    QString description() const override;
    QString keyUrl() const override { return QStringLiteral("https://aistudio.google.com/apikey"); }
    QList<ModelInfo> builtInModels() const override;
    void refreshModels() override;

    void start(Job *job) override;
    ChatStream *chat(const QString &model, const QJsonArray &messages, const QJsonArray &tools) override;

private:
    net::Headers headers() const;
    void startImage(Job *job);
    void startVideo(Job *job);
    void finishVideoFromUri(Job *job, const QString &uri, int attempt);
};

} // namespace director

// SPDX-License-Identifier: MIT
#pragma once

#include "provider.h"

namespace director {

// Any server that speaks the OpenAI REST dialect: OpenAI itself, local servers (Ollama,
// LM Studio, vLLM, LocalAI), gateways, and many hosted APIs. Users add these in Preferences
// with a base URL and a list of models with their capabilities.
//   chat  -> /chat/completions      image -> /images/generations, /images/edits
//   voice -> /audio/speech          stt   -> /audio/transcriptions
class OpenAICompatProvider : public Provider
{
    Q_OBJECT
public:
    struct Config
    {
        QString id;
        QString name;
        QString baseUrl;
        bool needsKey = true;
        QJsonObject toJson() const;
        static Config fromJson(const QJsonObject &o);
    };

    OpenAICompatProvider(const Config &config, QNetworkAccessManager *nam, SecretStore *secrets,
                         QObject *parent = nullptr);

    QString id() const override { return m_config.id; }
    QString name() const override { return m_config.name; }
    QString description() const override;
    bool needsKey() const override { return m_config.needsKey; }
    QList<ModelInfo> builtInModels() const override { return {}; }
    void refreshModels() override;
    Config config() const { return m_config; }

    void start(Job *job) override;
    ChatStream *chat(const QString &model, const QJsonArray &messages, const QJsonArray &tools) override;

private:
    QUrl url(const QString &path) const;
    net::Headers headers() const;
    void startImage(Job *job);
    void startVoice(Job *job);
    void startStt(Job *job);

    Config m_config;
};

} // namespace director

// SPDX-License-Identifier: MIT
#pragma once

#include "provider.h"

namespace director {

// ElevenLabs: character voices (text-to-speech) and dictation (speech-to-text, Scribe).
class ElevenLabsProvider : public Provider
{
    Q_OBJECT
public:
    using Provider::Provider;

    QString id() const override { return QStringLiteral("elevenlabs"); }
    QString name() const override { return QStringLiteral("ElevenLabs"); }
    QString description() const override;
    QString keyUrl() const override { return QStringLiteral("https://elevenlabs.io/app/settings/api-keys"); }
    QList<ModelInfo> builtInModels() const override;
    bool reportsBalance() const override { return true; }
    void fetchBalance(BalanceCallback done) override;

    void start(Job *job) override;
    QJsonArray voices() const override { return m_voices; }
    void refreshVoices() override;
    void refreshModels() override { refreshVoices(); }

private:
    net::Headers headers() const;
    QJsonArray m_voices;
};

} // namespace director

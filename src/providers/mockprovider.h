// SPDX-License-Identifier: MIT
#pragma once

#include "provider.h"

namespace director {

class MediaService;

// Offline provider for trying the app and for tests. Draws placeholder sheets, renders
// test-pattern videos with ffmpeg, synthesizes tones for voice, and answers chat by echoing.
// In chat, a message "/tool name {json}" makes the mock call that tool.
class MockProvider : public Provider
{
    Q_OBJECT
public:
    MockProvider(QNetworkAccessManager *nam, SecretStore *secrets, MediaService *media,
                 QObject *parent = nullptr);

    QString id() const override { return QStringLiteral("mock"); }
    QString name() const override { return QStringLiteral("Mock (offline)"); }
    QString description() const override;
    bool needsKey() const override { return false; }
    QList<ModelInfo> builtInModels() const override;

    void start(Job *job) override;
    void resume(Job *job) override { start(job); }
    ChatStream *chat(const QString &model, const QJsonArray &messages, const QJsonArray &tools) override;
    QJsonArray voices() const override;

    void setDelayMs(int ms) { m_delay = ms; }

private:
    void makeImage(Job *job);
    void makeVideo(Job *job);
    void makeVoice(Job *job);

    MediaService *m_media;
    int m_delay = 600;
};

} // namespace director

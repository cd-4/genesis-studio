// SPDX-License-Identifier: MIT
#pragma once

#include "modelinfo.h"
#include "net.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QObject>
#include <QNetworkReply>
#include <QPointer>
#include <functional>

class QNetworkAccessManager;
class QNetworkReply;

namespace director {

class Job;
class SecretStore;

// A streaming chat completion. Emits text deltas, then finished() with the full assistant
// message in OpenAI format: {"role":"assistant","content":"...","tool_calls":[...]}.
class ChatStream : public QObject
{
    Q_OBJECT
public:
    using QObject::QObject;
    virtual void abort() = 0;

signals:
    void delta(const QString &text);
    void finished(const QJsonObject &message);
    void failed(const QString &error);
};

// Base class for one AI service. Each adapter maps the neutral Job request onto its API.
class Provider : public QObject
{
    Q_OBJECT
public:
    Provider(QNetworkAccessManager *nam, SecretStore *secrets, QObject *parent = nullptr);

    virtual QString id() const = 0;
    virtual QString name() const = 0;
    virtual QString description() const { return {}; }
    virtual QString keyUrl() const { return {}; } // where users get an API key
    virtual QString keyName() const { return id(); }
    virtual bool needsKey() const { return true; }
    bool ready() const;

    virtual QList<ModelInfo> builtInModels() const = 0;
    // Built-in + fetched from the service + added by the user (later entries win on id clash).
    QList<ModelInfo> models() const;
    ModelInfo model(const QString &id) const;
    void setCustomModels(const QList<ModelInfo> &models);
    QList<ModelInfo> customModels() const { return m_custom; }
    virtual void refreshModels() {}

    // Start a job. Must eventually call job->succeed/fail (or the job is canceled).
    virtual void start(Job *job) = 0;
    // Continue a job that was running when the app was closed (job->state has what start saved).
    virtual void resume(Job *job);
    virtual void cancel(Job *job);

    // Chat, if supported. Messages and tools use the OpenAI chat format.
    virtual ChatStream *chat(const QString &model, const QJsonArray &messages, const QJsonArray &tools);

    // Account balance, if the service reports one to a normal API key. `done` gets
    // {text: "$12.34", detail: "...", amount: 12.34, low: bool} or {error: "..."}.
    using BalanceCallback = std::function<void(const QJsonObject &)>;
    virtual bool reportsBalance() const { return false; }
    virtual void fetchBalance(BalanceCallback done) { done({{QStringLiteral("error"), QStringLiteral("not supported")}}); }

    // Extra provider info for the UI (e.g. ElevenLabs voices).
    virtual QJsonArray voices() const { return {}; }
    virtual void refreshVoices() {}

signals:
    void modelsChanged();
    void voicesChanged();
    void message(const QString &text);

protected:
    QString apiKey() const;
    QNetworkAccessManager *nam() const { return m_nam; }
    SecretStore *secrets() const { return m_secrets; }

    QNetworkReply *getReq(const QUrl &url, const net::Headers &headers, int timeoutMs = 60000);
    QNetworkReply *postJson(const QUrl &url, const net::Headers &headers, const QJsonObject &body,
                            int timeoutMs = 120000);
    // Downloads to a new file in the job's output dir, then calls `done(path)`.
    void download(Job *job, const QUrl &url, const net::Headers &headers, const QString &ext,
                  std::function<void(const QString &path)> done);
    // Writes bytes into the job's output dir and returns the path (empty on failure).
    QString saveOutput(Job *job, const QByteArray &bytes, const QString &ext);
    // Calls `fn` after `ms` unless the job finished or was deleted in between.
    void later(Job *job, int ms, std::function<void()> fn);
    bool failIfNoKey(Job *job);

    QList<ModelInfo> m_fetched;
    QList<ModelInfo> m_custom;

private:
    QNetworkAccessManager *m_nam;
    SecretStore *m_secrets;
};

// OpenAI-compatible streaming chat (/chat/completions with stream=true). Used by OpenRouter,
// Google (compat endpoint), xAI and custom OpenAI-compatible servers.
class OpenAIChatStream : public ChatStream
{
    Q_OBJECT
public:
    OpenAIChatStream(QNetworkAccessManager *nam, const QUrl &url, const net::Headers &headers,
                     const QJsonObject &body, QObject *parent = nullptr);
    void abort() override;

private:
    void consume();
    void handleEvent(const QByteArray &data);
    void finish();

    QPointer<QNetworkReply> m_reply;
    QByteArray m_buffer;
    QByteArray m_raw;
    QString m_content;
    QJsonArray m_toolCalls;
    bool m_done = false;
    bool m_sawEvent = false;
};

} // namespace director

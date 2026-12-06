// SPDX-License-Identifier: MIT
#pragma once

#include "../mcp/mcpclient.h"
#include "provider.h"

namespace director {

class McpAuth;

// A generation service reached through the Model Context Protocol, e.g. Artlist's hosted MCP
// server. Its tools become models (capabilities inferred from names and schemas, adjustable by
// adding custom models), Director's requests are mapped onto each tool's input schema, and
// media in the results (inline data or URLs) are downloaded. Asynchronous tools are followed
// through a status tool when the server has one. The same tools are offered to the assistant.
class McpProvider : public Provider
{
    Q_OBJECT
public:
    struct Config
    {
        QString id;
        QString name;
        QString url;
        QString description;
        QString clientMetadataUrl; // OAuth client-ID metadata document (when no dynamic registration)
        bool builtIn = false;
        QJsonObject toJson() const;
        static Config fromJson(const QJsonObject &o);
    };

    McpProvider(const Config &config, QNetworkAccessManager *nam, SecretStore *secrets, QObject *parent = nullptr);

    QString id() const override { return m_config.id; }
    QString name() const override { return m_config.name; }
    QString description() const override;
    QString keyUrl() const override { return {}; }
    QString keyName() const override { return QStringLiteral("mcp-") + m_config.id; }
    bool needsKey() const override { return !m_openServer; }
    QList<ModelInfo> builtInModels() const override;
    void refreshModels() override;
    void start(Job *job) override;

    Config config() const { return m_config; }
    QJsonArray tools() const { return m_tools; }
    bool signedIn() const;
    QString authStatus() const { return m_authStatus; }
    void signIn();
    void signOut();
    void setManualToken(const QString &accessToken);

    // Calls a tool with the stored token, refreshing it once if it expired.
    void callTool(const QString &tool, const QJsonObject &args, QObject *context, McpClient::Callback cb);

    // ---- pure helpers (unit tested)
    static QStringList inferCaps(const QJsonObject &tool);
    static QJsonObject mapArguments(const QJsonObject &inputSchema, Job *job);
    // Media in a tools/call result: [{data, mimeType}] or [{url}].
    static QList<QJsonObject> extractMedia(const QJsonObject &result);
    static QString findTaskId(const QJsonObject &result);
    static QString resultText(const QJsonObject &result);

signals:
    void authChanged();

private:
    QJsonObject token() const;
    void storeToken(const QJsonObject &token);
    void withFreshToken(QObject *context, std::function<void(const QString &error)> then);
    QString statusTool() const;
    void finishWithMedia(Job *job, const QList<QJsonObject> &media, const QJsonObject &result);
    void pollStatus(Job *job, const QString &taskId, int attempt);

    Config m_config;
    McpClient *m_client;
    McpAuth *m_auth;
    QJsonArray m_tools;
    QString m_authStatus;
    bool m_openServer = false; // answered without any token
};

} // namespace director

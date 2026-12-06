// SPDX-License-Identifier: MIT
#pragma once

#include <QJsonArray>
#include <QJsonObject>
#include <QList>
#include <QObject>
#include <QUrl>
#include <functional>

class QNetworkAccessManager;

namespace director {

// Minimal Model Context Protocol client over Streamable HTTP: JSON-RPC requests POSTed to one
// endpoint, answered with JSON or a server-sent-event stream. Handles the initialize
// handshake and the Mcp-Session-Id header.
class McpClient : public QObject
{
    Q_OBJECT
public:
    struct Reply
    {
        QJsonObject result;
        QString error;            // empty on success
        bool authRequired = false; // HTTP 401: sign in (again)
        QString resourceMetadata;  // from WWW-Authenticate, when present
    };
    using Callback = std::function<void(const Reply &)>;

    McpClient(QNetworkAccessManager *nam, QObject *parent = nullptr);

    void setEndpoint(const QUrl &url);
    QUrl endpoint() const { return m_endpoint; }
    void setAccessToken(const QString &token);
    void reset(); // forget the session (e.g. after signing in again)

    void listTools(QObject *context, Callback cb);
    void callTool(const QString &name, const QJsonObject &arguments, QObject *context, Callback cb,
                  int timeoutMs = 600000);
    // Any JSON-RPC method (initializes first if needed).
    void request(const QString &method, const QJsonObject &params, QObject *context, Callback cb,
                 int timeoutMs = 120000);

    // Parses a JSON or SSE response body and returns the JSON-RPC message with `id`.
    static QJsonObject parseResponse(const QByteArray &body, const QString &contentType, int id);

private:
    void ensureInitialized(std::function<void(const Reply &)> then);
    void post(const QJsonObject &message, int timeoutMs, QObject *context,
              std::function<void(const Reply &, const QJsonObject &message)> cb);

    QNetworkAccessManager *m_nam;
    QUrl m_endpoint;
    QString m_token;
    QString m_session;
    bool m_initialized = false;
    bool m_initializing = false;
    QList<std::function<void(const Reply &)>> m_waiting;
    int m_nextId = 1;
};

} // namespace director

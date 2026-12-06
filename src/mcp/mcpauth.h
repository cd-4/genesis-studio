// SPDX-License-Identifier: MIT
#pragma once

#include <QJsonObject>
#include <QObject>
#include <QPointer>
#include <QUrl>
#include <functional>

class QNetworkAccessManager;
class QTcpServer;

namespace director {

// OAuth 2.1 sign-in for MCP servers, following the MCP authorization spec:
//  1. protected-resource metadata -> authorization server metadata
//  2. a client id: dynamic client registration when offered, otherwise a client-ID metadata
//     document (an HTTPS URL describing Director, see docs/oauth/client-metadata.json)
//  3. authorization code + PKCE (S256) in the system browser, redirected to a loopback port
//  4. token exchange; refresh tokens are used to stay signed in
// The resulting token object is stored in the OS keychain by the caller.
class McpAuth : public QObject
{
    Q_OBJECT
public:
    McpAuth(QNetworkAccessManager *nam, QObject *parent = nullptr);
    ~McpAuth() override;

    // `resourceMetadata` may come from a 401's WWW-Authenticate header (optional).
    void signIn(const QUrl &mcpEndpoint, const QString &clientMetadataUrl, const QString &resourceMetadata = {});
    void cancel();
    // Uses token["refresh_token"]; calls back with the new token object or an error.
    void refresh(const QJsonObject &token, QObject *context, std::function<void(const QJsonObject &, const QString &)> cb);

    // The loopback port Director listens on during sign-in (listed in the client metadata).
    static constexpr quint16 kLoopbackPort = 47863;
    static QByteArray newVerifier();
    static QString challengeFor(const QByteArray &verifier);
    static bool expired(const QJsonObject &token, int marginSeconds = 60);

    // Opens URLs in the browser; tests replace it.
    std::function<void(const QUrl &)> openUrl;

signals:
    void status(const QString &message);
    void finished(const QJsonObject &token);
    void failed(const QString &error);

private:
    void getJson(const QUrl &url, std::function<void(const QJsonObject &, int status)> cb);
    void discoverAuthServer(const QStringList &candidates, int index);
    void obtainClientId();
    void startBrowserFlow();
    void handleCallback(const QByteArray &requestLine, QObject *socket);
    void exchange(const QString &code);
    void fail(const QString &error);

    QNetworkAccessManager *m_nam;
    QPointer<QTcpServer> m_server;
    QUrl m_endpoint;
    QString m_clientMetadataUrl;
    QJsonObject m_resource; // protected-resource metadata
    QJsonObject m_as;       // authorization server metadata
    QString m_clientId;
    QString m_redirectUri;
    QByteArray m_verifier;
    QString m_state;
    bool m_active = false;
};

} // namespace director

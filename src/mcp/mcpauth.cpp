// SPDX-License-Identifier: MIT
#include "mcpauth.h"

#include "../providers/net.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QDesktopServices>
#include <QJsonArray>
#include <QJsonDocument>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QRandomGenerator>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTimer>
#include <QUrlQuery>

namespace director {

namespace {
QByteArray base64Url(const QByteArray &bytes)
{
    return bytes.toBase64(QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals);
}

QByteArray randomBytes(int n)
{
    QByteArray out(n, Qt::Uninitialized);
    for (int i = 0; i < n; ++i)
        out[i] = char(QRandomGenerator::system()->bounded(256));
    return out;
}

// application/x-www-form-urlencoded, encoding everything outside the unreserved set ("+" too).
QByteArray formEncode(const QUrlQuery &q)
{
    QByteArray out;
    for (const auto &[k, v] : q.queryItems(QUrl::FullyDecoded)) {
        if (!out.isEmpty())
            out += '&';
        out += QUrl::toPercentEncoding(k) + '=' + QUrl::toPercentEncoding(v);
    }
    return out;
}

QUrl origin(const QUrl &url)
{
    QUrl o;
    o.setScheme(url.scheme());
    o.setHost(url.host());
    o.setPort(url.port());
    return o;
}

QUrl wellKnown(const QUrl &base, const QString &name)
{
    // RFC 8414: insert the well-known segment between the host and any path.
    QUrl u = origin(base);
    QString path = base.path();
    while (path.endsWith(QLatin1Char('/')))
        path.chop(1);
    u.setPath(QStringLiteral("/.well-known/") + name + path);
    return u;
}

const char *kDoneHtml =
    "<!doctype html><meta charset=utf-8><title>Director</title>"
    "<body style=\"font-family:sans-serif;background:#111116;color:#ececf1;display:flex;align-items:center;"
    "justify-content:center;height:100vh\"><div><h2>%1</h2><p>You can close this tab and return to Director.</p></div>";
} // namespace

McpAuth::McpAuth(QNetworkAccessManager *nam, QObject *parent)
    : QObject(parent)
    , m_nam(nam)
    , openUrl([](const QUrl &u) { QDesktopServices::openUrl(u); })
{
}

McpAuth::~McpAuth()
{
    cancel();
}

QByteArray McpAuth::newVerifier()
{
    return base64Url(randomBytes(48)); // 64 characters, within RFC 7636's 43..128
}

QString McpAuth::challengeFor(const QByteArray &verifier)
{
    return QString::fromLatin1(base64Url(QCryptographicHash::hash(verifier, QCryptographicHash::Sha256)));
}

bool McpAuth::expired(const QJsonObject &token, int marginSeconds)
{
    const qint64 at = qint64(token.value(QStringLiteral("expires_at")).toDouble());
    return at > 0 && QDateTime::currentSecsSinceEpoch() + marginSeconds >= at;
}

void McpAuth::fail(const QString &error)
{
    cancel();
    emit failed(error);
}

void McpAuth::cancel()
{
    m_active = false;
    if (m_server) {
        m_server->close();
        m_server->deleteLater();
    }
}

void McpAuth::getJson(const QUrl &url, std::function<void(const QJsonObject &, int)> cb)
{
    auto *reply = m_nam->get(net::request(url, {{"Accept", "application/json"}}, 30000));
    net::onFinished(reply, this, [cb](const net::Response &r) { cb(r.ok() ? r.json() : QJsonObject(), r.status); });
}

void McpAuth::signIn(const QUrl &mcpEndpoint, const QString &clientMetadataUrl, const QString &resourceMetadata)
{
    cancel();
    m_active = true;
    m_endpoint = mcpEndpoint;
    m_clientMetadataUrl = clientMetadataUrl;
    m_resource = {};
    m_as = {};
    emit status(tr("Looking up how to sign in…"));
    const QUrl prm = resourceMetadata.isEmpty() ? wellKnown(mcpEndpoint, QStringLiteral("oauth-protected-resource")) : QUrl(resourceMetadata);
    getJson(prm, [this, mcpEndpoint](const QJsonObject &meta, int) {
        if (!m_active)
            return;
        auto tryWith = [this, mcpEndpoint](const QJsonObject &m) {
            m_resource = m;
            QStringList candidates;
            const QString as = m.value(QStringLiteral("authorization_servers")).toArray().at(0).toString();
            if (!as.isEmpty()) {
                candidates << wellKnown(QUrl(as), QStringLiteral("oauth-authorization-server")).toString()
                           << wellKnown(QUrl(as), QStringLiteral("openid-configuration")).toString();
            }
            // Some servers publish the authorization metadata on the MCP host itself.
            candidates << wellKnown(origin(mcpEndpoint), QStringLiteral("oauth-authorization-server")).toString();
            discoverAuthServer(candidates, 0);
        };
        if (!meta.isEmpty()) {
            tryWith(meta);
            return;
        }
        // Fall back to the root well-known location.
        getJson(wellKnown(origin(mcpEndpoint), QStringLiteral("oauth-protected-resource")), [this, tryWith](const QJsonObject &m2, int) {
            if (m_active)
                tryWith(m2);
        });
    });
}

void McpAuth::discoverAuthServer(const QStringList &candidates, int index)
{
    if (index >= candidates.size()) {
        fail(tr("This MCP server does not publish OAuth metadata. Paste an access token instead."));
        return;
    }
    getJson(QUrl(candidates[index]), [this, candidates, index](const QJsonObject &meta, int) {
        if (!m_active)
            return;
        if (meta.value(QStringLiteral("authorization_endpoint")).toString().isEmpty()) {
            discoverAuthServer(candidates, index + 1);
            return;
        }
        m_as = meta;
        obtainClientId();
    });
}

void McpAuth::obtainClientId()
{
    // Listen first so the redirect URI (with its port) is known for registration.
    m_server = new QTcpServer(this);
    if (!m_server->listen(QHostAddress::LocalHost, kLoopbackPort) && !m_server->listen(QHostAddress::LocalHost, 0)) {
        fail(tr("Could not open a local port for the sign-in redirect."));
        return;
    }
    m_redirectUri = QStringLiteral("http://127.0.0.1:%1/callback").arg(m_server->serverPort());
    connect(m_server, &QTcpServer::newConnection, this, [this] {
        while (auto *s = m_server ? m_server->nextPendingConnection() : nullptr) {
            connect(s, &QTcpSocket::readyRead, this, [this, s] {
                if (!s->canReadLine())
                    return;
                handleCallback(s->readLine(), s);
            });
            connect(s, &QTcpSocket::disconnected, s, &QObject::deleteLater);
        }
    });

    const QString registration = m_as.value(QStringLiteral("registration_endpoint")).toString();
    if (!registration.isEmpty()) {
        emit status(tr("Registering Genesis Studio with the server…"));
        const QJsonObject body{{QStringLiteral("client_name"), QStringLiteral("Genesis Studio")},
                               {QStringLiteral("client_uri"), QStringLiteral("https://github.com/cd-4/genesis-studio")},
                               {QStringLiteral("redirect_uris"), QJsonArray{m_redirectUri}},
                               {QStringLiteral("grant_types"), QJsonArray{QStringLiteral("authorization_code"), QStringLiteral("refresh_token")}},
                               {QStringLiteral("response_types"), QJsonArray{QStringLiteral("code")}},
                               {QStringLiteral("token_endpoint_auth_method"), QStringLiteral("none")}};
        auto req = net::request(QUrl(registration), {}, 30000);
        req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
        net::onFinished(m_nam->post(req, QJsonDocument(body).toJson()), this, [this](const net::Response &r) {
            if (!m_active)
                return;
            m_clientId = r.json().value(QStringLiteral("client_id")).toString();
            if (!r.ok() || m_clientId.isEmpty()) {
                fail(tr("Client registration failed: %1").arg(r.errorMessage()));
                return;
            }
            startBrowserFlow();
        });
        return;
    }
    if (m_as.value(QStringLiteral("client_id_metadata_document_supported")).toBool() && !m_clientMetadataUrl.isEmpty()) {
        m_clientId = m_clientMetadataUrl;
        startBrowserFlow();
        return;
    }
    fail(tr("This server only accepts pre-registered apps. Paste an access token instead, or ask the "
            "provider to allow Director."));
}

void McpAuth::startBrowserFlow()
{
    m_verifier = newVerifier();
    m_state = QString::fromLatin1(base64Url(randomBytes(16)));
    QUrl url(m_as.value(QStringLiteral("authorization_endpoint")).toString());
    QUrlQuery q(url);
    q.addQueryItem(QStringLiteral("response_type"), QStringLiteral("code"));
    q.addQueryItem(QStringLiteral("client_id"), m_clientId);
    q.addQueryItem(QStringLiteral("redirect_uri"), m_redirectUri);
    q.addQueryItem(QStringLiteral("code_challenge"), challengeFor(m_verifier));
    q.addQueryItem(QStringLiteral("code_challenge_method"), QStringLiteral("S256"));
    q.addQueryItem(QStringLiteral("state"), m_state);
    QStringList scopes;
    for (const auto &s : m_resource.value(QStringLiteral("scopes_supported")).toArray())
        scopes << s.toString();
    if (!scopes.isEmpty())
        q.addQueryItem(QStringLiteral("scope"), scopes.join(QLatin1Char(' ')));
    const QString resource = m_resource.value(QStringLiteral("resource")).toString();
    if (!resource.isEmpty())
        q.addQueryItem(QStringLiteral("resource"), resource);
    url.setQuery(q);
    emit status(tr("Finish signing in in your browser…"));
    openUrl(url);
    QTimer::singleShot(5 * 60 * 1000, this, [this] {
        if (m_active && m_server)
            fail(tr("Sign-in timed out."));
    });
}

void McpAuth::handleCallback(const QByteArray &requestLine, QObject *socketObj)
{
    auto *socket = qobject_cast<QTcpSocket *>(socketObj);
    // "GET /callback?code=...&state=... HTTP/1.1"
    const QList<QByteArray> parts = requestLine.split(' ');
    const QUrl url(QStringLiteral("http://127.0.0.1") + QString::fromLatin1(parts.value(1)));
    const QUrlQuery q(url);
    auto respond = [socket](const QString &title) {
        if (!socket)
            return;
        const QByteArray html = QString::fromLatin1(kDoneHtml).arg(title.toHtmlEscaped()).toUtf8();
        socket->write("HTTP/1.1 200 OK\r\nContent-Type: text/html; charset=utf-8\r\nConnection: close\r\nContent-Length: "
                      + QByteArray::number(html.size()) + "\r\n\r\n" + html);
        socket->disconnectFromHost();
    };
    if (url.path() != QLatin1String("/callback")) {
        respond(tr("Not found"));
        return;
    }
    if (!m_active || q.queryItemValue(QStringLiteral("state")) != m_state) {
        respond(tr("This sign-in link is not valid any more."));
        return;
    }
    const QString error = q.queryItemValue(QStringLiteral("error"));
    if (!error.isEmpty()) {
        respond(tr("Sign-in was not completed"));
        fail(tr("Sign-in failed: %1 %2").arg(error, q.queryItemValue(QStringLiteral("error_description"), QUrl::FullyDecoded)));
        return;
    }
    respond(tr("Signed in"));
    exchange(q.queryItemValue(QStringLiteral("code"), QUrl::FullyDecoded));
}

void McpAuth::exchange(const QString &code)
{
    emit status(tr("Finishing sign-in…"));
    const QString tokenEndpoint = m_as.value(QStringLiteral("token_endpoint")).toString();
    QUrlQuery form;
    form.addQueryItem(QStringLiteral("grant_type"), QStringLiteral("authorization_code"));
    form.addQueryItem(QStringLiteral("code"), code);
    form.addQueryItem(QStringLiteral("redirect_uri"), m_redirectUri);
    form.addQueryItem(QStringLiteral("client_id"), m_clientId);
    form.addQueryItem(QStringLiteral("code_verifier"), QString::fromLatin1(m_verifier));
    const QString resource = m_resource.value(QStringLiteral("resource")).toString();
    if (!resource.isEmpty())
        form.addQueryItem(QStringLiteral("resource"), resource);
    auto req = net::request(QUrl(tokenEndpoint), {{"Accept", "application/json"}}, 30000);
    req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/x-www-form-urlencoded"));
    net::onFinished(m_nam->post(req, formEncode(form)), this, [this, tokenEndpoint, resource](const net::Response &r) {
        const auto j = r.json();
        if (!r.ok() || j.value(QStringLiteral("access_token")).toString().isEmpty()) {
            fail(tr("Could not get an access token: %1").arg(r.errorMessage()));
            return;
        }
        QJsonObject token{{QStringLiteral("access_token"), j.value(QStringLiteral("access_token"))},
                          {QStringLiteral("refresh_token"), j.value(QStringLiteral("refresh_token"))},
                          {QStringLiteral("token_endpoint"), tokenEndpoint},
                          {QStringLiteral("client_id"), m_clientId},
                          {QStringLiteral("resource"), resource}};
        if (j.contains(QStringLiteral("expires_in")))
            token.insert(QStringLiteral("expires_at"), double(QDateTime::currentSecsSinceEpoch() + j.value(QStringLiteral("expires_in")).toInt()));
        cancel();
        emit finished(token);
    });
}

void McpAuth::refresh(const QJsonObject &token, QObject *context, std::function<void(const QJsonObject &, const QString &)> cb)
{
    const QString refreshToken = token.value(QStringLiteral("refresh_token")).toString();
    const QString endpoint = token.value(QStringLiteral("token_endpoint")).toString();
    if (refreshToken.isEmpty() || endpoint.isEmpty()) {
        cb({}, tr("Signed out: please sign in again."));
        return;
    }
    QUrlQuery form;
    form.addQueryItem(QStringLiteral("grant_type"), QStringLiteral("refresh_token"));
    form.addQueryItem(QStringLiteral("refresh_token"), refreshToken);
    form.addQueryItem(QStringLiteral("client_id"), token.value(QStringLiteral("client_id")).toString());
    if (!token.value(QStringLiteral("resource")).toString().isEmpty())
        form.addQueryItem(QStringLiteral("resource"), token.value(QStringLiteral("resource")).toString());
    auto req = net::request(QUrl(endpoint), {{"Accept", "application/json"}}, 30000);
    req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/x-www-form-urlencoded"));
    net::onFinished(m_nam->post(req, formEncode(form)), context, [token, cb](const net::Response &r) {
        const auto j = r.json();
        if (!r.ok() || j.value(QStringLiteral("access_token")).toString().isEmpty()) {
            cb({}, tr("Signed out: please sign in again."));
            return;
        }
        QJsonObject t = token;
        t.insert(QStringLiteral("access_token"), j.value(QStringLiteral("access_token")));
        if (j.contains(QStringLiteral("refresh_token")))
            t.insert(QStringLiteral("refresh_token"), j.value(QStringLiteral("refresh_token")));
        if (j.contains(QStringLiteral("expires_in")))
            t.insert(QStringLiteral("expires_at"), double(QDateTime::currentSecsSinceEpoch() + j.value(QStringLiteral("expires_in")).toInt()));
        cb(t, {});
    });
}

} // namespace director

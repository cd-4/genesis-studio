// SPDX-License-Identifier: MIT
#include "mcpclient.h"

#include "../providers/net.h"

#include <QJsonDocument>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QPointer>
#include <QRegularExpression>

namespace director {

namespace {
const QString kProtocolVersion = QStringLiteral("2025-06-18");
}

McpClient::McpClient(QNetworkAccessManager *nam, QObject *parent)
    : QObject(parent)
    , m_nam(nam)
{
}

void McpClient::setEndpoint(const QUrl &url)
{
    if (url != m_endpoint)
        reset();
    m_endpoint = url;
}

void McpClient::setAccessToken(const QString &token)
{
    m_token = token;
}

void McpClient::reset()
{
    m_session.clear();
    m_initialized = false;
}

QJsonObject McpClient::parseResponse(const QByteArray &body, const QString &contentType, int id)
{
    auto matches = [id](const QJsonObject &o) {
        return o.contains(QStringLiteral("id")) && o.value(QStringLiteral("id")).toInt(-1) == id;
    };
    if (contentType.contains(QLatin1String("event-stream"))) {
        // Events are separated by blank lines; data lines may be split across several lines.
        QByteArray data;
        auto flush = [&]() -> QJsonObject {
            const auto doc = QJsonDocument::fromJson(data);
            data.clear();
            if (doc.isObject() && matches(doc.object()))
                return doc.object();
            if (doc.isArray())
                for (const auto &v : doc.array())
                    if (matches(v.toObject()))
                        return v.toObject();
            return {};
        };
        for (QByteArray line : body.split('\n')) {
            line = line.trimmed();
            if (line.startsWith("data:")) {
                data += line.mid(5).trimmed();
            } else if (line.isEmpty() && !data.isEmpty()) {
                const auto o = flush();
                if (!o.isEmpty())
                    return o;
            }
        }
        if (!data.isEmpty())
            return flush();
        return {};
    }
    const auto doc = QJsonDocument::fromJson(body);
    if (doc.isArray()) {
        for (const auto &v : doc.array())
            if (matches(v.toObject()))
                return v.toObject();
        return {};
    }
    return doc.object();
}

void McpClient::post(const QJsonObject &message, int timeoutMs, QObject *context,
                     std::function<void(const Reply &, const QJsonObject &)> cb)
{
    net::Headers headers{{"Accept", "application/json, text/event-stream"},
                         {"MCP-Protocol-Version", kProtocolVersion.toUtf8()}};
    if (!m_token.isEmpty())
        headers.append({"Authorization", "Bearer " + m_token.toUtf8()});
    if (!m_session.isEmpty())
        headers.append({"Mcp-Session-Id", m_session.toUtf8()});
    auto req = net::request(m_endpoint, headers, timeoutMs);
    req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    QNetworkReply *reply = m_nam->post(req, QJsonDocument(message).toJson(QJsonDocument::Compact));
    const int id = message.value(QStringLiteral("id")).toInt(-1);
    QPointer<McpClient> self(this);
    QPointer<QObject> ctx(context);
    connect(reply, &QNetworkReply::finished, this, [self, ctx, reply, id, cb] {
        reply->deleteLater();
        if (!self || !ctx)
            return;
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QByteArray body = reply->readAll();
        const QString session = QString::fromUtf8(reply->rawHeader("Mcp-Session-Id"));
        if (!session.isEmpty())
            self->m_session = session;
        Reply r;
        if (status == 401) {
            r.authRequired = true;
            r.error = tr("Sign-in required");
            static const QRegularExpression meta(QStringLiteral("resource_metadata=\"([^\"]+)\""));
            const auto m = meta.match(QString::fromUtf8(reply->rawHeader("WWW-Authenticate")));
            if (m.hasMatch())
                r.resourceMetadata = m.captured(1);
            cb(r, {});
            return;
        }
        if (status == 404 && !self->m_session.isEmpty()) {
            self->reset(); // the session expired on the server
            r.error = tr("The MCP session expired; try again.");
            cb(r, {});
            return;
        }
        if (reply->error() != QNetworkReply::NoError && status < 200) {
            r.error = reply->errorString();
            cb(r, {});
            return;
        }
        if (status >= 400) {
            net::Response nr;
            nr.status = status;
            nr.body = body;
            r.error = nr.errorMessage();
            cb(r, {});
            return;
        }
        if (id < 0) { // notification: 202 Accepted, no body
            cb(r, {});
            return;
        }
        const QJsonObject msg = parseResponse(body, reply->header(QNetworkRequest::ContentTypeHeader).toString(), id);
        if (msg.isEmpty()) {
            r.error = tr("The MCP server sent no response.");
        } else if (msg.contains(QStringLiteral("error"))) {
            const auto e = msg.value(QStringLiteral("error")).toObject();
            r.error = e.value(QStringLiteral("message")).toString(tr("MCP error %1").arg(e.value(QStringLiteral("code")).toInt()));
        } else {
            r.result = msg.value(QStringLiteral("result")).toObject();
        }
        cb(r, msg);
    });
}

void McpClient::ensureInitialized(std::function<void(const Reply &)> then)
{
    if (m_initialized) {
        then({});
        return;
    }
    m_waiting.append(std::move(then));
    if (m_initializing)
        return;
    m_initializing = true;
    const QJsonObject init{{QStringLiteral("jsonrpc"), QStringLiteral("2.0")},
                           {QStringLiteral("id"), m_nextId++},
                           {QStringLiteral("method"), QStringLiteral("initialize")},
                           {QStringLiteral("params"), QJsonObject{{QStringLiteral("protocolVersion"), kProtocolVersion},
                                                                  {QStringLiteral("capabilities"), QJsonObject{}},
                                                                  {QStringLiteral("clientInfo"), QJsonObject{{QStringLiteral("name"), QStringLiteral("Genesis Studio")},
                                                                                                             {QStringLiteral("version"), QStringLiteral(DIRECTOR_VERSION)}}}}}};
    post(init, 60000, this, [this](const Reply &r, const QJsonObject &) {
        m_initializing = false;
        if (r.error.isEmpty()) {
            m_initialized = true;
            post({{QStringLiteral("jsonrpc"), QStringLiteral("2.0")}, {QStringLiteral("method"), QStringLiteral("notifications/initialized")}},
                 30000, this, [](const Reply &, const QJsonObject &) {});
        }
        const auto waiting = m_waiting;
        m_waiting.clear();
        for (const auto &w : waiting)
            w(r);
    });
}

void McpClient::request(const QString &method, const QJsonObject &params, QObject *context, Callback cb, int timeoutMs)
{
    QPointer<QObject> ctx(context);
    ensureInitialized([this, method, params, ctx, cb, timeoutMs](const Reply &init) {
        if (!ctx)
            return;
        if (!init.error.isEmpty()) {
            cb(init);
            return;
        }
        const QJsonObject msg{{QStringLiteral("jsonrpc"), QStringLiteral("2.0")},
                              {QStringLiteral("id"), m_nextId++},
                              {QStringLiteral("method"), method},
                              {QStringLiteral("params"), params}};
        post(msg, timeoutMs, ctx, [cb](const Reply &r, const QJsonObject &) { cb(r); });
    });
}

void McpClient::listTools(QObject *context, Callback cb)
{
    request(QStringLiteral("tools/list"), {}, context, std::move(cb));
}

void McpClient::callTool(const QString &name, const QJsonObject &arguments, QObject *context, Callback cb, int timeoutMs)
{
    request(QStringLiteral("tools/call"), {{QStringLiteral("name"), name}, {QStringLiteral("arguments"), arguments}},
            context, std::move(cb), timeoutMs);
}

} // namespace director

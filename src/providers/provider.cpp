// SPDX-License-Identifier: MIT
#include "provider.h"

#include "../jobs/job.h"
#include "../secrets/secretstore.h"

#include <QJsonDocument>
#include <algorithm>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QTimer>

namespace director {

Provider::Provider(QNetworkAccessManager *nam, SecretStore *secrets, QObject *parent)
    : QObject(parent)
    , m_nam(nam)
    , m_secrets(secrets)
{
}

bool Provider::ready() const
{
    return !needsKey() || !apiKey().isEmpty();
}

QString Provider::apiKey() const
{
    return m_secrets ? m_secrets->get(keyName()) : QString();
}

QList<ModelInfo> Provider::models() const
{
    QList<ModelInfo> out;
    auto addAll = [&](const QList<ModelInfo> &list) {
        for (ModelInfo m : list) {
            m.provider = id();
            auto it = std::find_if(out.begin(), out.end(), [&](const ModelInfo &x) { return x.id == m.id; });
            if (it != out.end())
                *it = m;
            else
                out << m;
        }
    };
    addAll(builtInModels());
    // Fetched models only add new ids; built-in entries carry better capability data.
    for (ModelInfo m : m_fetched) {
        m.provider = id();
        if (std::none_of(out.cbegin(), out.cend(), [&](const ModelInfo &x) { return x.id == m.id; }))
            out << m;
    }
    addAll(m_custom);
    return out;
}

ModelInfo Provider::model(const QString &modelId) const
{
    for (const auto &m : models())
        if (m.id == modelId)
            return m;
    ModelInfo unknown;
    unknown.provider = id();
    unknown.id = modelId;
    return unknown;
}

void Provider::setCustomModels(const QList<ModelInfo> &models)
{
    m_custom = models;
    for (auto &m : m_custom) {
        m.provider = id();
        m.custom = true;
    }
    emit modelsChanged();
}

void Provider::resume(Job *job)
{
    job->fail(tr("This job was interrupted and %1 cannot resume it. Run it again.").arg(name()));
}

void Provider::cancel(Job *job)
{
    job->cancel();
}

ChatStream *Provider::chat(const QString &, const QJsonArray &, const QJsonArray &)
{
    return nullptr;
}

QNetworkReply *Provider::getReq(const QUrl &url, const net::Headers &headers, int timeoutMs)
{
    return m_nam->get(net::request(url, headers, timeoutMs));
}

QNetworkReply *Provider::postJson(const QUrl &url, const net::Headers &headers, const QJsonObject &body,
                                  int timeoutMs)
{
    auto req = net::request(url, headers, timeoutMs);
    req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    return m_nam->post(req, QJsonDocument(body).toJson(QJsonDocument::Compact));
}

void Provider::download(Job *job, const QUrl &url, const net::Headers &headers, const QString &ext,
                        std::function<void(const QString &)> done)
{
    job->setProgress(job->progress(), tr("Downloading result…"));
    auto *reply = getReq(url, headers, 600000);
    net::onFinished(reply, job, [this, job, ext, done](const net::Response &r) {
        if (!r.ok()) {
            job->fail(tr("Download failed: %1").arg(r.errorMessage()));
            return;
        }
        QString e = ext;
        if (e.isEmpty())
            e = net::extForMime(r.contentType.section(QLatin1Char(';'), 0, 0));
        const QString path = saveOutput(job, r.body, e);
        if (path.isEmpty())
            job->fail(tr("Could not save the result to disk."));
        else
            done(path);
    });
}

QString Provider::saveOutput(Job *job, const QByteArray &bytes, const QString &ext)
{
    const QString path = job->outputPath(ext);
    return net::writeFile(path, bytes) ? path : QString();
}

void Provider::later(Job *job, int ms, std::function<void()> fn)
{
    QPointer<Job> guard(job);
    QTimer::singleShot(ms, job, [guard, fn = std::move(fn)] {
        if (guard && guard->isActive())
            fn();
    });
}

bool Provider::failIfNoKey(Job *job)
{
    if (ready())
        return false;
    job->fail(tr("No API key for %1. Add one in Preferences → Providers.").arg(name()));
    return true;
}

// ------------------------------------------------------------------ OpenAIChatStream

OpenAIChatStream::OpenAIChatStream(QNetworkAccessManager *nam, const QUrl &url,
                                   const net::Headers &headers, const QJsonObject &body,
                                   QObject *parent)
    : ChatStream(parent)
{
    QJsonObject b = body;
    b.insert(QStringLiteral("stream"), true);
    auto req = net::request(url, headers, 300000);
    req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    req.setRawHeader("Accept", "text/event-stream");
    m_reply = nam->post(req, QJsonDocument(b).toJson(QJsonDocument::Compact));
    connect(m_reply, &QNetworkReply::readyRead, this, &OpenAIChatStream::consume);
    connect(m_reply, &QNetworkReply::finished, this, [this] {
        QNetworkReply *reply = m_reply;
        reply->deleteLater(); // always, whatever happened
        if (m_done)
            return;
        consume();
        if (m_done)
            return;
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (status >= 400 || reply->error() != QNetworkReply::NoError) {
            net::Response r;
            r.status = status;
            r.body = m_raw;
            r.networkError = reply->errorString();
            m_done = true;
            // A connection dropped mid-stream must not be saved as a complete answer.
            emit failed(m_sawEvent ? tr("The connection closed before the reply finished: %1").arg(reply->errorString())
                                   : r.errorMessage());
            return;
        }
        if (!m_sawEvent && !m_raw.trimmed().isEmpty()) {
            // Some servers ignore stream=true and answer with one JSON body.
            const auto obj = QJsonDocument::fromJson(m_raw).object();
            const auto msg = obj.value(QStringLiteral("choices")).toArray().at(0).toObject()
                                 .value(QStringLiteral("message")).toObject();
            m_content = msg.value(QStringLiteral("content")).toString();
            m_toolCalls = msg.value(QStringLiteral("tool_calls")).toArray();
            if (!m_content.isEmpty())
                emit delta(m_content);
        }
        finish();
    });
}

void OpenAIChatStream::abort()
{
    m_done = true;
    if (m_reply)
        m_reply->abort();
}

void OpenAIChatStream::consume()
{
    if (!m_reply || m_done)
        return;
    const QByteArray chunk = m_reply->readAll();
    m_raw += chunk; // kept whole for error messages and the non-streaming fallback
    if (m_raw.size() > 4 * 1024 * 1024)
        m_raw = m_raw.right(1024 * 1024);
    const int status = m_reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (status >= 400)
        return;
    m_buffer += chunk;
    int nl;
    while (!m_done && (nl = m_buffer.indexOf('\n')) >= 0) {
        const QByteArray line = m_buffer.left(nl).trimmed();
        m_buffer.remove(0, nl + 1);
        if (!line.startsWith("data:"))
            continue;
        m_sawEvent = true;
        const QByteArray data = line.mid(5).trimmed();
        if (data == "[DONE]") {
            finish();
            return;
        }
        handleEvent(data);
    }
}

void OpenAIChatStream::handleEvent(const QByteArray &data)
{
    const auto obj = QJsonDocument::fromJson(data).object();
    if (obj.contains(QStringLiteral("error"))) {
        m_done = true;
        net::Response r;
        r.body = data;
        emit failed(r.errorMessage());
        return;
    }
    const auto choice = obj.value(QStringLiteral("choices")).toArray().at(0).toObject();
    const auto d = choice.value(QStringLiteral("delta")).toObject();
    const QString text = d.value(QStringLiteral("content")).toString();
    if (!text.isEmpty()) {
        m_content += text;
        emit delta(text);
    }
    for (const auto &tcv : d.value(QStringLiteral("tool_calls")).toArray()) {
        const auto tc = tcv.toObject();
        const int index = tc.value(QStringLiteral("index")).toInt(int(m_toolCalls.size()));
        while (m_toolCalls.size() <= index)
            m_toolCalls.append(QJsonObject{{QStringLiteral("type"), QStringLiteral("function")},
                                           {QStringLiteral("function"), QJsonObject{{QStringLiteral("name"), QString()}, {QStringLiteral("arguments"), QString()}}}});
        auto cur = m_toolCalls[index].toObject();
        if (tc.contains(QStringLiteral("id")) && !tc.value(QStringLiteral("id")).toString().isEmpty())
            cur.insert(QStringLiteral("id"), tc.value(QStringLiteral("id")));
        auto fn = cur.value(QStringLiteral("function")).toObject();
        const auto dfn = tc.value(QStringLiteral("function")).toObject();
        if (dfn.contains(QStringLiteral("name")))
            fn.insert(QStringLiteral("name"), fn.value(QStringLiteral("name")).toString() + dfn.value(QStringLiteral("name")).toString());
        if (dfn.contains(QStringLiteral("arguments")))
            fn.insert(QStringLiteral("arguments"), fn.value(QStringLiteral("arguments")).toString() + dfn.value(QStringLiteral("arguments")).toString());
        cur.insert(QStringLiteral("function"), fn);
        m_toolCalls[index] = cur;
    }
}

void OpenAIChatStream::finish()
{
    if (m_done)
        return;
    m_done = true;
    QJsonObject msg{{QStringLiteral("role"), QStringLiteral("assistant")},
                    {QStringLiteral("content"), m_content}};
    if (!m_toolCalls.isEmpty()) {
        QJsonArray calls;
        for (int i = 0; i < m_toolCalls.size(); ++i) {
            auto c = m_toolCalls[i].toObject();
            if (c.value(QStringLiteral("id")).toString().isEmpty())
                c.insert(QStringLiteral("id"), QStringLiteral("call_%1").arg(i));
            calls.append(c);
        }
        msg.insert(QStringLiteral("tool_calls"), calls);
    }
    emit finished(msg);
}

} // namespace director

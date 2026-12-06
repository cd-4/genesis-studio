// SPDX-License-Identifier: MIT
#include "mcpprovider.h"

#include "../jobs/job.h"
#include "../mcp/mcpauth.h"
#include "../secrets/secretstore.h"

#include <QJsonDocument>
#include <QRegularExpression>

namespace director {

namespace {

const QStringList kMediaExt{QStringLiteral(".mp4"), QStringLiteral(".mov"), QStringLiteral(".webm"), QStringLiteral(".png"),
                            QStringLiteral(".jpg"), QStringLiteral(".jpeg"), QStringLiteral(".webp"), QStringLiteral(".mp3"),
                            QStringLiteral(".wav"), QStringLiteral(".m4a")};

bool looksLikeMediaUrl(const QString &s)
{
    if (!s.startsWith(QLatin1String("http://")) && !s.startsWith(QLatin1String("https://")))
        return false;
    const QString path = QUrl(s).path().toLower();
    return std::any_of(kMediaExt.cbegin(), kMediaExt.cend(), [&](const QString &e) { return path.endsWith(e); });
}

void collectUrls(const QJsonValue &v, const QString &key, QStringList &media, QStringList &other)
{
    if (v.isString()) {
        const QString s = v.toString();
        if (looksLikeMediaUrl(s))
            media << s;
        else if ((s.startsWith(QLatin1String("https://")) || s.startsWith(QLatin1String("http://")))
                 && (key.contains(QLatin1String("url")) || key.contains(QLatin1String("download"))))
            other << s;
    } else if (v.isArray()) {
        for (const auto &x : v.toArray())
            collectUrls(x, key, media, other);
    } else if (v.isObject()) {
        const auto o = v.toObject();
        for (auto it = o.begin(); it != o.end(); ++it)
            collectUrls(it.value(), it.key().toLower(), media, other);
    }
}

QString findKey(const QJsonValue &v, const QStringList &keys)
{
    if (v.isObject()) {
        const auto o = v.toObject();
        for (const QString &k : keys)
            if (o.value(k).isString() && !o.value(k).toString().isEmpty())
                return o.value(k).toString();
            else if (o.value(k).isDouble())
                return QString::number(qint64(o.value(k).toDouble()));
        for (auto it = o.begin(); it != o.end(); ++it) {
            const QString f = findKey(it.value(), keys);
            if (!f.isEmpty())
                return f;
        }
    } else if (v.isArray()) {
        for (const auto &x : v.toArray()) {
            const QString f = findKey(x, keys);
            if (!f.isEmpty())
                return f;
        }
    }
    return {};
}

QString lowerOf(const QJsonObject &tool)
{
    return (tool.value(QStringLiteral("name")).toString() + QLatin1Char(' ') + tool.value(QStringLiteral("title")).toString()
            + QLatin1Char(' ') + tool.value(QStringLiteral("description")).toString())
        .toLower();
}

} // namespace

QJsonObject McpProvider::Config::toJson() const
{
    return {{QStringLiteral("id"), id},
            {QStringLiteral("name"), name},
            {QStringLiteral("url"), url},
            {QStringLiteral("description"), description},
            {QStringLiteral("clientMetadataUrl"), clientMetadataUrl}};
}

McpProvider::Config McpProvider::Config::fromJson(const QJsonObject &o)
{
    Config c;
    c.id = o.value(QStringLiteral("id")).toString();
    c.name = o.value(QStringLiteral("name")).toString(c.id);
    c.url = o.value(QStringLiteral("url")).toString();
    c.description = o.value(QStringLiteral("description")).toString();
    c.clientMetadataUrl = o.value(QStringLiteral("clientMetadataUrl")).toString();
    return c;
}

McpProvider::McpProvider(const Config &config, QNetworkAccessManager *nam, SecretStore *secrets, QObject *parent)
    : Provider(nam, secrets, parent)
    , m_config(config)
    , m_client(new McpClient(nam, this))
    , m_auth(new McpAuth(nam, this))
{
    m_client->setEndpoint(QUrl(config.url));
    connect(m_auth, &McpAuth::status, this, [this](const QString &s) {
        m_authStatus = s;
        emit authChanged();
    });
    connect(m_auth, &McpAuth::failed, this, [this](const QString &e) {
        m_authStatus = e;
        emit authChanged();
        emit message(tr("%1: %2").arg(name(), e));
    });
    connect(m_auth, &McpAuth::finished, this, [this](const QJsonObject &token) {
        storeToken(token);
        m_authStatus = tr("Signed in");
        m_client->reset();
        emit authChanged();
        refreshModels();
    });
}

QString McpProvider::description() const
{
    QString d = m_config.description.isEmpty() ? tr("MCP server at %1").arg(m_config.url) : m_config.description;
    if (!m_tools.isEmpty())
        d += QLatin1Char(' ') + tr("%n tool(s) available.", "", int(m_tools.size()));
    return d;
}

QJsonObject McpProvider::token() const
{
    const QString raw = apiKey();
    if (raw.isEmpty())
        return {};
    const auto doc = QJsonDocument::fromJson(raw.toUtf8());
    if (doc.isObject())
        return doc.object();
    return {{QStringLiteral("access_token"), raw}}; // a pasted token or an environment variable
}

void McpProvider::storeToken(const QJsonObject &token)
{
    if (secrets())
        secrets()->set(keyName(), token.isEmpty() ? QString() : QString::fromUtf8(QJsonDocument(token).toJson(QJsonDocument::Compact)));
    m_client->setAccessToken(token.value(QStringLiteral("access_token")).toString());
}

bool McpProvider::signedIn() const
{
    return !token().value(QStringLiteral("access_token")).toString().isEmpty();
}

void McpProvider::signIn()
{
    m_auth->signIn(QUrl(m_config.url), m_config.clientMetadataUrl);
}

void McpProvider::signOut()
{
    m_auth->cancel();
    storeToken({});
    m_tools = {};
    m_authStatus.clear();
    m_client->reset();
    emit authChanged();
    emit modelsChanged();
}

void McpProvider::setManualToken(const QString &accessToken)
{
    storeToken(accessToken.trimmed().isEmpty() ? QJsonObject() : QJsonObject{{QStringLiteral("access_token"), accessToken.trimmed()}});
    m_client->reset();
    m_authStatus = accessToken.trimmed().isEmpty() ? QString() : tr("Using a pasted token");
    emit authChanged();
    refreshModels();
}

void McpProvider::withFreshToken(QObject *context, std::function<void(const QString &)> then)
{
    const QJsonObject t = token();
    m_client->setAccessToken(t.value(QStringLiteral("access_token")).toString());
    if (!McpAuth::expired(t)) {
        then({});
        return;
    }
    m_auth->refresh(t, context, [this, then](const QJsonObject &fresh, const QString &error) {
        if (!error.isEmpty()) {
            then(error);
            return;
        }
        storeToken(fresh);
        then({});
    });
}

void McpProvider::callTool(const QString &tool, const QJsonObject &args, QObject *context, McpClient::Callback cb)
{
    QPointer<QObject> ctx(context);
    withFreshToken(context, [this, tool, args, ctx, cb](const QString &error) {
        if (!ctx)
            return;
        if (!error.isEmpty()) {
            McpClient::Reply r;
            r.error = error;
            r.authRequired = true;
            cb(r);
            return;
        }
        m_client->callTool(tool, args, ctx, [this, cb](const McpClient::Reply &r) {
            if (r.authRequired) {
                m_authStatus = tr("Sign in again");
                emit authChanged();
            }
            cb(r);
        });
    });
}

void McpProvider::refreshModels()
{
    if (m_config.builtIn && !signedIn())
        return; // known to need sign-in: don't contact the server until the user does

    withFreshToken(this, [this](const QString &) {
        const bool hadToken = signedIn();
        m_client->listTools(this, [this, hadToken](const McpClient::Reply &r) {
            if (r.authRequired) {
                m_openServer = false;
                if (hadToken) {
                    m_authStatus = tr("Sign in again");
                    emit authChanged();
                }
                return;
            }
            if (!r.error.isEmpty()) {
                if (hadToken)
                    emit message(tr("%1: %2").arg(name(), r.error));
                return;
            }
            m_openServer = !hadToken;
            m_tools = r.result.value(QStringLiteral("tools")).toArray();
            emit authChanged();
            emit modelsChanged();
        });
    });
}

QStringList McpProvider::inferCaps(const QJsonObject &tool)
{
    const QString s = lowerOf(tool);
    const QString name = tool.value(QStringLiteral("name")).toString().toLower();
    QStringList caps;
    if (name.contains(QLatin1String("status")) || name.startsWith(QLatin1String("get_")) || name.startsWith(QLatin1String("check"))
        || name.startsWith(QLatin1String("list")) || name.startsWith(QLatin1String("search")))
        return caps; // helpers, not generators
    const auto props = tool.value(QStringLiteral("inputSchema")).toObject().value(QStringLiteral("properties")).toObject();
    bool imageInput = false, videoInput = false;
    for (auto it = props.begin(); it != props.end(); ++it) {
        const QString k = it.key().toLower();
        if (k.contains(QLatin1String("video")))
            videoInput = true;
        else if (k.contains(QLatin1String("image")) || k.contains(QLatin1String("reference")))
            imageInput = true;
    }
    const bool video = name.contains(QLatin1String("video")) || (s.contains(QLatin1String("video")) && !name.contains(QLatin1String("image")));
    if (name.contains(QLatin1String("voice")) || name.contains(QLatin1String("speech")) || name.contains(QLatin1String("tts")))
        caps << Cap::Voice;
    else if (video) {
        if (name.contains(QLatin1String("extend")) || s.contains(QLatin1String("extend")))
            caps << Cap::VideoExtend;
        if (!name.contains(QLatin1String("extend")))
            caps << Cap::Video;
        if (videoInput && (s.contains(QLatin1String("edit")) || s.contains(QLatin1String("video-to-video")) || s.contains(QLatin1String("video to video"))))
            caps << Cap::VideoEdit;
    } else if (name.contains(QLatin1String("image")) || s.contains(QLatin1String("image"))) {
        caps << Cap::Image;
        if (imageInput)
            caps << Cap::ImageEdit;
    }
    return caps;
}

QList<ModelInfo> McpProvider::builtInModels() const
{
    QList<ModelInfo> out;
    for (const auto &tv : m_tools) {
        const auto t = tv.toObject();
        ModelInfo m;
        m.provider = id();
        m.id = t.value(QStringLiteral("name")).toString();
        m.name = t.value(QStringLiteral("title")).toString(m.id);
        m.caps = inferCaps(t);
        m.notes = t.value(QStringLiteral("description")).toString().left(300);
        const auto props = t.value(QStringLiteral("inputSchema")).toObject().value(QStringLiteral("properties")).toObject();
        for (auto it = props.begin(); it != props.end(); ++it) {
            const QString k = it.key().toLower();
            const bool array = it.value().toObject().value(QStringLiteral("type")).toString() == QLatin1String("array");
            if (k.contains(QLatin1String("video")))
                m.acceptsRefVideo = true;
            else if (k.contains(QLatin1String("first")) || k.contains(QLatin1String("start_image")))
                m.firstFrame = true;
            else if (k.contains(QLatin1String("last")) || k.contains(QLatin1String("end_image")))
                m.lastFrame = true;
            else if (k.contains(QLatin1String("image")) || k.contains(QLatin1String("reference")))
                m.maxRefImages = std::max(m.maxRefImages, array ? 4 : 1);
        }
        if (!m.id.isEmpty())
            out << m;
    }
    return out;
}

QJsonObject McpProvider::mapArguments(const QJsonObject &inputSchema, Job *job)
{
    const auto params = job->params();
    const auto props = inputSchema.value(QStringLiteral("properties")).toObject();
    const bool voice = job->capability() == Cap::Voice;
    QJsonObject args;
    QStringList refs = job->refs();
    auto fits = [](const QJsonObject &schema, const QJsonValue &v) {
        const auto e = schema.value(QStringLiteral("enum")).toArray();
        return e.isEmpty() || e.contains(v);
    };
    auto asType = [](const QJsonObject &schema, double number, const QString &suffix) -> QJsonValue {
        const QString type = schema.value(QStringLiteral("type")).toString();
        if (type == QLatin1String("string"))
            return QString::number(number) + suffix;
        if (type == QLatin1String("integer"))
            return qint64(number);
        return number;
    };
    for (auto it = props.begin(); it != props.end(); ++it) {
        const QString k = it.key();
        const QString lk = k.toLower();
        const auto schema = it.value().toObject();
        const bool array = schema.value(QStringLiteral("type")).toString() == QLatin1String("array");
        QJsonValue v;
        if (lk.contains(QLatin1String("prompt")) || lk == QLatin1String("text") || lk == QLatin1String("script")
            || lk == QLatin1String("description") || lk == QLatin1String("instruction") || lk == QLatin1String("instructions")
            || lk == QLatin1String("input") || lk == QLatin1String("query")) {
            if (lk.contains(QLatin1String("negative")))
                continue;
            v = voice ? params.value(QStringLiteral("text")).toString(job->prompt()) : job->prompt();
        } else if (lk.contains(QLatin1String("aspect")) || lk == QLatin1String("ratio")) {
            v = params.value(QStringLiteral("aspectRatio"));
        } else if (lk.contains(QLatin1String("duration")) || lk == QLatin1String("seconds") || lk == QLatin1String("length")) {
            if (params.contains(QStringLiteral("duration")))
                v = asType(schema, params.value(QStringLiteral("duration")).toDouble(), schema.value(QStringLiteral("type")).toString() == QLatin1String("string") ? QStringLiteral("s") : QString());
        } else if (lk.contains(QLatin1String("resolution"))) {
            v = params.value(QStringLiteral("resolution"));
        } else if (lk.contains(QLatin1String("voice"))) {
            v = params.value(QStringLiteral("voiceId"));
        } else if ((lk.contains(QLatin1String("first")) || lk.contains(QLatin1String("start"))) && lk.contains(QLatin1String("frame"))) {
            if (!params.value(QStringLiteral("firstFrame")).toString().isEmpty())
                v = net::dataUri(params.value(QStringLiteral("firstFrame")).toString());
        } else if ((lk.contains(QLatin1String("last")) || lk.contains(QLatin1String("end"))) && lk.contains(QLatin1String("frame"))) {
            if (!params.value(QStringLiteral("lastFrame")).toString().isEmpty())
                v = net::dataUri(params.value(QStringLiteral("lastFrame")).toString());
        } else if (lk.contains(QLatin1String("video"))) {
            if (!job->refVideo().isEmpty())
                v = net::dataUri(job->refVideo());
        } else if (lk.contains(QLatin1String("image")) || lk.contains(QLatin1String("reference"))) {
            if (refs.isEmpty())
                continue;
            if (array) {
                QJsonArray arr;
                for (const QString &r : refs)
                    arr.append(net::dataUri(r));
                v = arr;
            } else {
                v = net::dataUri(refs.takeFirst());
            }
        }
        if (v.isUndefined() || v.isNull() || (v.isString() && v.toString().isEmpty()))
            continue;
        if (!fits(schema, v))
            continue;
        args.insert(k, v);
    }
    return args;
}

QString McpProvider::resultText(const QJsonObject &result)
{
    QStringList parts;
    for (const auto &cv : result.value(QStringLiteral("content")).toArray()) {
        const auto c = cv.toObject();
        if (c.value(QStringLiteral("type")).toString() == QLatin1String("text"))
            parts << c.value(QStringLiteral("text")).toString();
    }
    return parts.join(QLatin1Char('\n'));
}

QList<QJsonObject> McpProvider::extractMedia(const QJsonObject &result)
{
    QList<QJsonObject> out;
    QStringList media, other;
    for (const auto &cv : result.value(QStringLiteral("content")).toArray()) {
        const auto c = cv.toObject();
        const QString type = c.value(QStringLiteral("type")).toString();
        if ((type == QLatin1String("image") || type == QLatin1String("audio") || type == QLatin1String("video"))
            && !c.value(QStringLiteral("data")).toString().isEmpty()) {
            out << QJsonObject{{QStringLiteral("data"), c.value(QStringLiteral("data"))}, {QStringLiteral("mimeType"), c.value(QStringLiteral("mimeType"))}};
        } else if (type == QLatin1String("resource_link")) {
            media << c.value(QStringLiteral("uri")).toString();
        } else if (type == QLatin1String("resource")) {
            const auto r = c.value(QStringLiteral("resource")).toObject();
            if (!r.value(QStringLiteral("blob")).toString().isEmpty())
                out << QJsonObject{{QStringLiteral("data"), r.value(QStringLiteral("blob"))}, {QStringLiteral("mimeType"), r.value(QStringLiteral("mimeType"))}};
            else if (r.value(QStringLiteral("uri")).toString().startsWith(QLatin1String("http")))
                media << r.value(QStringLiteral("uri")).toString();
        } else if (type == QLatin1String("text")) {
            const QString text = c.value(QStringLiteral("text")).toString();
            const auto doc = QJsonDocument::fromJson(text.toUtf8());
            if (!doc.isNull()) {
                collectUrls(doc.isObject() ? QJsonValue(doc.object()) : QJsonValue(doc.array()), QString(), media, other);
            } else {
                static const QRegularExpression url(QStringLiteral(R"(https?://[^\s"'<>)\]]+)"));
                for (auto it = url.globalMatch(text); it.hasNext();) {
                    const QString u = it.next().captured(0);
                    if (looksLikeMediaUrl(u))
                        media << u;
                }
            }
        }
    }
    collectUrls(result.value(QStringLiteral("structuredContent")), QString(), media, other);
    media.removeDuplicates();
    for (const QString &u : media)
        out << QJsonObject{{QStringLiteral("url"), u}};
    if (out.isEmpty())
        for (const QString &u : other)
            out << QJsonObject{{QStringLiteral("url"), u}};
    return out;
}

QString McpProvider::findTaskId(const QJsonObject &result)
{
    const QStringList keys{QStringLiteral("generation_id"), QStringLiteral("generationId"), QStringLiteral("job_id"), QStringLiteral("jobId"),
                           QStringLiteral("task_id"), QStringLiteral("taskId"), QStringLiteral("request_id"), QStringLiteral("requestId"),
                           QStringLiteral("id")};
    QString id = findKey(result.value(QStringLiteral("structuredContent")), keys);
    if (!id.isEmpty())
        return id;
    for (const auto &cv : result.value(QStringLiteral("content")).toArray()) {
        const QString text = cv.toObject().value(QStringLiteral("text")).toString();
        const auto doc = QJsonDocument::fromJson(text.toUtf8());
        if (doc.isObject())
            id = findKey(doc.object(), keys);
        if (id.isEmpty()) {
            static const QRegularExpression re(QStringLiteral(R"((?:generation|job|task|request)[ _-]?id\W{0,3}([A-Za-z0-9_-]{6,}))"),
                                               QRegularExpression::CaseInsensitiveOption);
            const auto m = re.match(text);
            if (m.hasMatch())
                id = m.captured(1);
        }
        if (!id.isEmpty())
            return id;
    }
    return {};
}

QString McpProvider::statusTool() const
{
    for (const auto &tv : m_tools) {
        const QString n = tv.toObject().value(QStringLiteral("name")).toString().toLower();
        if (n.contains(QLatin1String("status")) || (n.startsWith(QLatin1String("get")) && (n.contains(QLatin1String("generation")) || n.contains(QLatin1String("job")))))
            return tv.toObject().value(QStringLiteral("name")).toString();
    }
    return {};
}

void McpProvider::start(Job *job)
{
    if (!m_openServer && !signedIn()) {
        job->fail(tr("Sign in to %1 in Preferences → Providers first.").arg(name()));
        return;
    }
    QJsonObject tool;
    for (const auto &tv : m_tools)
        if (tv.toObject().value(QStringLiteral("name")).toString() == job->model)
            tool = tv.toObject();
    if (tool.isEmpty()) {
        job->fail(tr("%1 has no tool named \"%2\". Refresh the model lists in Preferences.").arg(name(), job->model));
        return;
    }
    const QJsonObject args = mapArguments(tool.value(QStringLiteral("inputSchema")).toObject(), job);
    job->setProgress(-1, tr("Calling %1…").arg(job->model));
    callTool(job->model, args, job, [this, job](const McpClient::Reply &r) {
        if (!r.error.isEmpty()) {
            job->fail(r.error);
            return;
        }
        if (r.result.value(QStringLiteral("isError")).toBool()) {
            job->fail(resultText(r.result).left(500));
            return;
        }
        const auto media = extractMedia(r.result);
        if (!media.isEmpty()) {
            finishWithMedia(job, media, r.result);
            return;
        }
        const QString taskId = findTaskId(r.result);
        if (!taskId.isEmpty() && !statusTool().isEmpty()) {
            job->setState({{QStringLiteral("taskId"), taskId}});
            job->setProgress(-1, tr("Generating on %1…").arg(name()));
            later(job, 8000, [this, job, taskId] { pollStatus(job, taskId, 0); });
            return;
        }
        job->fail(tr("%1 returned no media. %2").arg(name(), resultText(r.result).left(400)));
    });
}

void McpProvider::pollStatus(Job *job, const QString &taskId, int attempt)
{
    const QString tool = statusTool();
    QJsonObject schema;
    for (const auto &tv : m_tools)
        if (tv.toObject().value(QStringLiteral("name")).toString() == tool)
            schema = tv.toObject().value(QStringLiteral("inputSchema")).toObject();
    QJsonObject args;
    const auto props = schema.value(QStringLiteral("properties")).toObject();
    for (auto it = props.begin(); it != props.end(); ++it)
        if (it.key().toLower().contains(QLatin1String("id")))
            args.insert(it.key(), taskId);
    if (args.isEmpty())
        args.insert(QStringLiteral("id"), taskId);
    callTool(tool, args, job, [this, job, taskId, attempt](const McpClient::Reply &r) {
        if (!r.error.isEmpty() && !r.authRequired && attempt < 200) {
            later(job, 15000, [this, job, taskId, attempt] { pollStatus(job, taskId, attempt + 1); });
            return;
        }
        if (!r.error.isEmpty()) {
            job->fail(r.error);
            return;
        }
        const auto media = extractMedia(r.result);
        if (!media.isEmpty()) {
            finishWithMedia(job, media, r.result);
            return;
        }
        const QString text = resultText(r.result);
        const QString status = findKey(r.result.value(QStringLiteral("structuredContent")), {QStringLiteral("status"), QStringLiteral("state")}).toLower();
        if (r.result.value(QStringLiteral("isError")).toBool() || status.contains(QLatin1String("fail")) || status.contains(QLatin1String("error"))
            || status.contains(QLatin1String("cancel"))) {
            job->fail(tr("%1: %2").arg(name(), text.left(400)));
            return;
        }
        if (attempt >= 225) { // ~30 minutes
            job->fail(tr("%1 did not finish in time. Check your Artlist library.").arg(name()));
            return;
        }
        job->setProgress(-1, text.isEmpty() ? tr("Generating on %1…").arg(name()) : text.left(120));
        later(job, 8000, [this, job, taskId, attempt] { pollStatus(job, taskId, attempt + 1); });
    });
}

void McpProvider::finishWithMedia(Job *job, const QList<QJsonObject> &media, const QJsonObject &result)
{
    const QJsonObject info{{QStringLiteral("text"), resultText(result).left(2000)}};
    const auto first = media.first();
    if (first.contains(QStringLiteral("data"))) {
        const QString path = saveOutput(job, QByteArray::fromBase64(first.value(QStringLiteral("data")).toString().toLatin1()),
                                        net::extForMime(first.value(QStringLiteral("mimeType")).toString()));
        path.isEmpty() ? job->fail(tr("Could not save the result.")) : job->succeed({path}, info);
        return;
    }
    download(job, QUrl(first.value(QStringLiteral("url")).toString()), {}, QString(), [job, info](const QString &p) { job->succeed({p}, info); });
}

} // namespace director

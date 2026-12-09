// SPDX-License-Identifier: MIT
#include "director.h"

#include "../chat/chatsession.h"
#include "../core/cutlist.h"
#include "../core/jsonio.h"
#include "scrollspeed.h"

#include <QDateTime>
#include <QLocale>
#include "../core/project.h"
#include "../jobs/job.h"
#include "../jobs/jobqueue.h"
#include "../media/graybox.h"
#include "../media/mediaservice.h"
#include "../prompt/mentionresolver.h"
#include "../prompt/promptcomposer.h"
#include "../prompt/templatestore.h"
#include "../providers/provider.h"
#include "../providers/mcpprovider.h"
#include "../providers/net.h"
#include "../providers/providerregistry.h"
#include "../secrets/secretstore.h"

#include <QAudioInput>
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDesktopServices>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QJsonDocument>
#include <QLocale>
#include <QMediaCaptureSession>
#include <QMediaFormat>
#include <QMediaRecorder>
#include <QNetworkAccessManager>
#include <QRegularExpression>
#include <QSettings>
#include <QStandardPaths>
#include <QUrl>
#include <QUuid>

namespace director {

namespace {
const QString kSlug = QStringLiteral("slug");
const QString kName = QStringLiteral("name");

QVariantList toVariantList(const QList<QJsonObject> &list)
{
    QVariantList out;
    out.reserve(list.size());
    for (const auto &o : list)
        out << o.toVariantMap();
    return out;
}

// Copies the listed keys from `fields` into `obj`.
void merge(QJsonObject &obj, const QVariantMap &fields, const QStringList &allowed)
{
    for (auto it = fields.cbegin(); it != fields.cend(); ++it)
        if (allowed.contains(it.key()))
            obj.insert(it.key(), QJsonValue::fromVariant(it.value()));
}

QJsonObject fn(const QString &name, const QString &description, const QJsonObject &properties,
               const QStringList &required = {})
{
    return {{QStringLiteral("type"), QStringLiteral("function")},
            {QStringLiteral("function"),
             QJsonObject{{QStringLiteral("name"), name},
                         {QStringLiteral("description"), description},
                         {QStringLiteral("parameters"),
                          QJsonObject{{QStringLiteral("type"), QStringLiteral("object")},
                                      {QStringLiteral("properties"), properties},
                                      {QStringLiteral("required"), QJsonArray::fromStringList(required)}}}}}};
}

QJsonObject str(const QString &description)
{
    return {{QStringLiteral("type"), QStringLiteral("string")}, {QStringLiteral("description"), description}};
}

const QStringList kPaidTools{QStringLiteral("generate_character_sheet"), QStringLiteral("generate_outfit_sheet"),
                             QStringLiteral("generate_location_image"), QStringLiteral("generate_take")};
} // namespace

Director::Director(const QString &configDir, QObject *parent)
    : QObject(parent)
    , m_configDir(configDir.isEmpty() ? QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation) : configDir)
    , m_nam(new QNetworkAccessManager(this))
    , m_secrets(new SecretStore(this))
    , m_media(new MediaService(this))
    , m_registry(new ProviderRegistry(m_nam, m_secrets, m_media, this))
    , m_jobs(new JobQueue(m_registry, this))
    , m_project(new Project(this))
    , m_templates(new TemplateStore)
    , m_chat(new ChatSession(m_registry, this))
{
    QDir().mkpath(m_configDir);
    m_templates->setUserDir(m_configDir);
    m_registry->load(QDir(m_configDir).filePath(QStringLiteral("providers.json")));

    connect(m_project, &Project::changed, this, [this] {
        ++m_revision;
        emit projectChanged();
    });
    connect(m_project, &Project::historyChanged, this, &Director::historyChanged);
    m_scroll = new ScrollSpeed(this);
    m_scroll->setFactor(QSettings().value(QStringLiteral("scrollSpeed"), ScrollSpeed::DefaultFactor).toDouble());
    QCoreApplication::instance()->installEventFilter(m_scroll);
    // Editing a project counts as working on it (recorded at most once a minute).
    connect(m_project, &Project::historyChanged, this, [this] {
        if (m_project->isOpen() && (!m_lastRecentTouch.isValid() || m_lastRecentTouch.elapsed() > 60000))
            addRecent(m_project->root());
    });
    connect(m_jobs, &JobQueue::jobsChanged, this, &Director::jobsChanged);
    connect(m_jobs, &JobQueue::jobFinished, this, &Director::onJobFinished);
    connect(m_registry, &ProviderRegistry::changed, this, [this] {
        ++m_providersRevision;
        emit providersChanged();
    });
    connect(m_registry, &ProviderRegistry::message, this, [this](const QString &m) { emit toast(m, QStringLiteral("warning")); });
    connect(m_secrets, &SecretStore::loaded, this, [this] {
        ++m_providersRevision;
        emit providersChanged();
        m_registry->refreshAll();
    });
    connect(m_secrets, &SecretStore::error, this, [this](const QString &m) { emit toast(m, QStringLiteral("error")); });
    m_secrets->load(m_registry->keyNames());

    // Balances: shortly after start, every 10 minutes, and a little after jobs finish or keys change.
    m_balanceTimer = new QTimer(this);
    m_balanceTimer->setInterval(10 * 60 * 1000);
    connect(m_balanceTimer, &QTimer::timeout, this, &Director::refreshBalances);
    m_balanceTimer->start();
    m_balanceSoon = new QTimer(this);
    m_balanceSoon->setSingleShot(true);
    m_balanceSoon->setInterval(4000);
    connect(m_balanceSoon, &QTimer::timeout, this, &Director::refreshBalances);
    connect(this, &Director::providersChanged, m_balanceSoon, qOverload<>(&QTimer::start));
    connect(m_jobs, &JobQueue::jobFinished, m_balanceSoon, qOverload<>(&QTimer::start));

    m_chat->setTools(chatTools());
    m_chat->setToolsProvider([this] {
        QJsonArray tools = chatTools();
        for (const auto &t : mcpChatTools())
            tools.append(t);
        return tools;
    });
    // Built-in generation tools and every MCP tool (they may spend credits) need confirmation.
    m_chat->setNeedsConfirmation([](const QString &name) { return kPaidTools.contains(name) || name.startsWith(QLatin1String("mcp_")); });
    m_chat->setAsyncToolHandler([this](const QString &name, const QJsonObject &args, std::function<void(const QJsonObject &)> done) {
        if (!m_mcpToolNames.contains(name))
            return false;
        const auto [providerId, tool] = m_mcpToolNames.value(name);
        auto *p = qobject_cast<McpProvider *>(m_registry->provider(providerId));
        if (!p || !m_project->isOpen())
            return false;
        const QString root = m_project->root();
        p->callTool(tool, args, this, [this, done, providerId, root](const McpClient::Reply &r) {
            if (!r.error.isEmpty()) {
                done({{QStringLiteral("ok"), false}, {QStringLiteral("error"), r.error}});
                return;
            }
            // Save any media into the project so the user can use it.
            QJsonArray files;
            const auto media = McpProvider::extractMedia(r.result);
            for (const auto &m : media) {
                if (!m.contains(QStringLiteral("data")) || m_project->root() != root)
                    continue;
                const QString rel = m_project->newFilePath(QStringLiteral("mcp/") + providerId, net::extForMime(m.value(QStringLiteral("mimeType")).toString()));
                if (net::writeFile(m_project->abs(rel), QByteArray::fromBase64(m.value(QStringLiteral("data")).toString().toLatin1())))
                    files.append(rel);
            }
            QJsonArray urls;
            for (const auto &m : media)
                if (m.contains(QStringLiteral("url")))
                    urls.append(m.value(QStringLiteral("url")));
            done({{QStringLiteral("ok"), !r.result.value(QStringLiteral("isError")).toBool()},
                  {QStringLiteral("text"), McpProvider::resultText(r.result).left(4000)},
                  {QStringLiteral("savedFiles"), files},
                  {QStringLiteral("urls"), urls}});
        });
        return true;
    });
    m_chat->setToolHandler([this](const QString &name, const QJsonObject &args) { return runTool(name, args); });
    m_chat->setSystemPrompt([this] {
        PromptComposer composer(*m_project, *m_templates);
        return composer.chatSystemPrompt(m_project->scene(m_currentScene).value(QStringLiteral("title")).toString());
    });
    connect(m_chat, &ChatSession::changed, this, &Director::chatChanged);
}

Director::~Director()
{
    m_chat->stop();
    delete m_templates;
}

// ===================================================================== properties

bool Director::projectOpen() const { return m_project->isOpen(); }
QString Director::projectName() const { return m_project->name(); }
QString Director::projectPath() const { return m_project->root(); }
QVariantMap Director::meta() const { return m_project->meta().toVariantMap(); }
QVariantMap Director::vibe() const { return m_project->vibe().toVariantMap(); }
QVariantList Director::characters() const { return toVariantList(m_project->characters()); }
QVariantList Director::locations() const { return toVariantList(m_project->locations()); }
QVariantList Director::performances() const { return toVariantList(m_project->performances()); }
QVariantList Director::scenes() const { return toVariantList(m_project->scenes()); }

namespace {
QString agoText(const QDateTime &when)
{
    if (!when.isValid())
        return {};
    const qint64 secs = when.secsTo(QDateTime::currentDateTime());
    if (secs < 60)
        return QObject::tr("just now");
    if (secs < 3600)
        return QObject::tr("%n minute(s) ago", nullptr, int(secs / 60));
    if (secs < 86400)
        return QObject::tr("%n hour(s) ago", nullptr, int(secs / 3600));
    if (secs < 2 * 86400)
        return QObject::tr("yesterday");
    if (secs < 30 * 86400)
        return QObject::tr("%n day(s) ago", nullptr, int(secs / 86400));
    return QLocale().toString(when.date(), QLocale::ShortFormat);
}
} // namespace

double Director::scrollSpeed() const { return m_scroll->factor(); }

void Director::setScrollSpeed(double factor)
{
    m_scroll->setFactor(factor);
    QSettings().setValue(QStringLiteral("scrollSpeed"), m_scroll->factor());
    emit scrollSpeedChanged();
}

// Most recently worked on first: {path, name, lastWorked (ISO time), ago ("2 hours ago")}.
QVariantList Director::recentProjects() const
{
    QSettings s;
    const QVariantMap times = s.value(QStringLiteral("recentProjectTimes")).toMap();
    QVariantList out;
    for (const QString &p : s.value(QStringLiteral("recentProjects")).toStringList()) {
        const QString meta = QDir(p).filePath(QLatin1String(Project::MetaFile));
        if (!QFileInfo::exists(meta))
            continue;
        QString name = readJsonObject(meta).value(QStringLiteral("name")).toString();
        if (name.isEmpty())
            name = QFileInfo(p).fileName();
        QDateTime when = QDateTime::fromString(times.value(p).toString(), Qt::ISODate);
        if (!when.isValid())
            when = QFileInfo(meta).lastModified();
        out << QVariantMap{{QStringLiteral("path"), p},
                           {QStringLiteral("name"), name},
                           {QStringLiteral("lastWorked"), when.toString(Qt::ISODate)},
                           {QStringLiteral("ago"), agoText(when)}};
    }
    return out;
}

QVariantList Director::jobs() const
{
    QVariantList out;
    for (Job *j : m_jobs->jobs()) {
        auto m = j->toJson().toVariantMap();
        m.remove(QStringLiteral("request")); // can be large (prompt text is kept below)
        m.insert(QStringLiteral("prompt"), j->prompt().left(2000));
        m.insert(QStringLiteral("capability"), j->capability());
        m.insert(QStringLiteral("active"), j->isActive());
        out << m;
    }
    return out;
}

int Director::activeJobs() const { return m_jobs->activeCount(); }

QVariantList Director::providers() const
{
    QVariantList out;
    for (Provider *p : m_registry->providers()) {
        QVariantList models;
        for (const auto &m : p->models())
            models << m.toJson().toVariantMap();
        out << QVariantMap{{QStringLiteral("id"), p->id()},
                           {kName, p->name()},
                           {QStringLiteral("description"), p->description()},
                           {QStringLiteral("keyUrl"), p->keyUrl()},
                           {QStringLiteral("needsKey"), p->needsKey()},
                           {QStringLiteral("hasKey"), m_secrets->has(p->keyName())},
                           {QStringLiteral("keyFromEnv"), !m_secrets->fromEnvironment(p->keyName()).isEmpty()},
                           {QStringLiteral("ready"), p->ready()},
                           {QStringLiteral("custom"), qobject_cast<OpenAICompatProvider *>(p) != nullptr},
                           {QStringLiteral("models"), models}};
        if (auto *m = qobject_cast<McpProvider *>(p)) {
            auto entry = out.takeLast().toMap();
            entry.insert(QStringLiteral("kind"), QStringLiteral("mcp"));
            entry.insert(QStringLiteral("signedIn"), m->signedIn());
            entry.insert(QStringLiteral("authStatus"), m->authStatus());
            entry.insert(QStringLiteral("toolCount"), m->tools().size());
            entry.insert(QStringLiteral("url"), m->config().url);
            entry.insert(QStringLiteral("custom"), !m->config().builtIn);
            out << entry;
        }
    }
    return out;
}

QVariantList Director::models() const
{
    QVariantList out;
    for (const auto &m : m_registry->models())
        out << m.toJson().toVariantMap();
    return out;
}

QVariantList Director::chatMessages() const
{
    QVariantList out;
    for (const auto &v : m_chat->messages()) {
        const auto m = v.toObject();
        const QString role = m.value(QStringLiteral("role")).toString();
        QVariantMap d{{QStringLiteral("role"), role}, {QStringLiteral("text"), m.value(QStringLiteral("content")).toString()}};
        if (role == QLatin1String("assistant")) {
            QVariantList calls;
            for (const auto &c : m.value(QStringLiteral("tool_calls")).toArray()) {
                const auto f = c.toObject().value(QStringLiteral("function")).toObject();
                calls << QVariantMap{{QStringLiteral("id"), c.toObject().value(QStringLiteral("id")).toString()},
                                     {kName, f.value(kName).toString()},
                                     {QStringLiteral("args"), f.value(QStringLiteral("arguments")).toString()}};
            }
            d.insert(QStringLiteral("toolCalls"), calls);
        } else if (role == QLatin1String("tool")) {
            d.insert(kName, m.value(kName).toString());
        }
        out << d;
    }
    return out;
}

QString Director::chatStreaming() const { return m_chat->streamingText(); }
bool Director::chatBusy() const { return m_chat->busy(); }
QString Director::chatError() const { return m_chat->lastError(); }

QVariantList Director::chatPending() const
{
    QVariantList out;
    for (const auto &c : m_chat->pendingCalls()) {
        const auto f = c.toObject().value(QStringLiteral("function")).toObject();
        const auto args = QJsonDocument::fromJson(f.value(QStringLiteral("arguments")).toString().toUtf8());
        out << QVariantMap{{QStringLiteral("id"), c.toObject().value(QStringLiteral("id")).toString()},
                           {kName, f.value(kName).toString()},
                           {QStringLiteral("args"), QString::fromUtf8(args.toJson(QJsonDocument::Indented)).trimmed()}};
    }
    return out;
}

void Director::setCurrentScene(const QString &s)
{
    if (s == m_currentScene)
        return;
    m_currentScene = s;
    emit currentSceneChanged();
}

bool Director::canUndo() const { return m_project->canUndo(); }
bool Director::canRedo() const { return m_project->canRedo(); }
QString Director::undoLabel() const { return m_project->undoLabel(); }
QString Director::redoLabel() const { return m_project->redoLabel(); }
bool Director::ffmpegAvailable() const { return MediaService::available(); }
QString Director::version() const { return QStringLiteral(DIRECTOR_VERSION); }
QString Director::keyStorage() const { return m_secrets->backendName(); }
QStringList Director::capabilities() const { return Cap::all(); }

QVariantList Director::vibePresets() const
{
    auto p = [](const char *n, const char *t) { return QVariantMap{{QStringLiteral("name"), QLatin1String(n)}, {QStringLiteral("text"), QLatin1String(t)}}; };
    return {
        p("Noir", "1940s film noir. High-contrast black and white, hard low-key lighting, venetian-blind shadows, rain-slicked streets, cigarette smoke, Dutch angles, 35mm film grain."),
        p("Cartoony", "Bright, bouncy 2D cartoon. Thick clean outlines, flat saturated colors, squash-and-stretch animation, exaggerated expressions, simple painted backgrounds."),
        p("Anime", "Cel-shaded Japanese anime. Crisp line art, expressive eyes, painterly skies, dramatic speed lines and lens flares, vibrant but soft color palette."),
        p("Claymation", "Stop-motion claymation. Handmade plasticine characters with visible fingerprints, miniature practical sets, slightly choppy 12 fps motion, warm tabletop lighting."),
        p("Documentary", "Naturalistic handheld documentary. Available light, muted realistic colors, shallow depth of field, observational framing, subtle camera shake."),
        p("Retro VHS", "1980s home video. VHS tape artifacts, chromatic bleeding, soft focus, timestamp-era camcorder look, saturated neon and warm tungsten light."),
        p("Storybook", "Watercolor children's storybook. Soft washes, visible paper texture, gentle pastel palette, rounded friendly character designs, calm camera moves."),
        p("Cyberpunk", "Neon cyberpunk night. Rain, holographic signage, teal and magenta lighting, dense vertical city, reflective surfaces, anamorphic lens flares."),
    };
}

QVariantList Director::outfitPresets() const
{
    auto p = [](const char *n, const char *t) { return QVariantMap{{QStringLiteral("name"), QLatin1String(n)}, {QStringLiteral("prompt"), QLatin1String(t)}}; };
    return {
        p("Sunny Day Attire", "Light summer clothes: short-sleeved shirt or sundress, shorts or light trousers, sneakers or sandals, sunglasses pushed up on the head."),
        p("Courtroom Attire", "Formal courtroom outfit: tailored dark suit or skirt suit, crisp white shirt, conservative tie or scarf, polished dress shoes."),
        p("Snow Attire", "Heavy winter gear: insulated parka with hood, knit hat, scarf, thick gloves, snow pants and waterproof boots."),
        p("Rain Gear", "Rain outfit: hooded raincoat, waterproof boots, carrying a closed umbrella."),
        p("Evening Formal", "Black-tie evening wear: tuxedo or elegant floor-length gown, formal shoes, understated jewelry."),
        p("Sleepwear", "Comfortable pajamas, a robe and slippers."),
        p("Workout", "Athletic wear: moisture-wicking top, track pants or leggings, running shoes, sweatband."),
    };
}

void Director::setError(const QString &e)
{
    m_lastError = e;
    emit lastErrorChanged();
    if (!e.isEmpty())
        emit toast(e, QStringLiteral("error"));
}

QString Director::pathFromUrl(const QString &url) const
{
    if (url.startsWith(QLatin1String("file:")))
        return QUrl(url).toLocalFile();
    return url;
}

QString Director::localPath(const QString &url) const { return pathFromUrl(url); }

QString Director::url(const QString &relOrAbs) const
{
    if (relOrAbs.isEmpty())
        return {};
    return QUrl::fromLocalFile(m_project->abs(relOrAbs)).toString();
}

// ===================================================================== project

// Moves the project to the top of the recent list and records when it was last worked on.
void Director::addRecent(const QString &path)
{
    QSettings s;
    QStringList list = s.value(QStringLiteral("recentProjects")).toStringList();
    list.removeAll(path);
    list.prepend(path);
    while (list.size() > 20)
        list.removeLast();
    QVariantMap times = s.value(QStringLiteral("recentProjectTimes")).toMap();
    times.insert(path, QDateTime::currentDateTime().toString(Qt::ISODate));
    for (auto it = times.begin(); it != times.end();)
        it = list.contains(it.key()) ? std::next(it) : times.erase(it);
    s.setValue(QStringLiteral("recentProjects"), list);
    s.setValue(QStringLiteral("recentProjectTimes"), times);
    m_lastRecentTouch.start();
    emit recentProjectsChanged();
}

void Director::forgetRecent(const QString &path)
{
    QSettings s;
    QStringList list = s.value(QStringLiteral("recentProjects")).toStringList();
    list.removeAll(path);
    s.setValue(QStringLiteral("recentProjects"), list);
    QVariantMap times = s.value(QStringLiteral("recentProjectTimes")).toMap();
    times.remove(path);
    s.setValue(QStringLiteral("recentProjectTimes"), times);
    emit recentProjectsChanged();
}

QString Director::projectsLocation() const
{
    const QString last = QSettings().value(QStringLiteral("projectsLocation")).toString();
    if (!last.isEmpty() && QFileInfo(last).isDir())
        return last;
    for (auto loc : {QStandardPaths::MoviesLocation, QStandardPaths::DocumentsLocation, QStandardPaths::HomeLocation}) {
        const QString p = QStandardPaths::writableLocation(loc);
        if (!p.isEmpty() && QFileInfo(p).isDir())
            return p;
    }
    return QDir::homePath();
}

QString Director::projectFolderFor(const QString &parentFolder, const QString &name) const
{
    const QString parent = pathFromUrl(parentFolder);
    if (parent.isEmpty())
        return {};
    // Keep the name readable (spaces, capitals) but drop characters no file system likes.
    QString base = name.trimmed();
    static const QRegularExpression bad(QStringLiteral("[<>:\"/\\\\|?*\\x00-\\x1f]"));
    base.replace(bad, QStringLiteral(" "));
    base = base.simplified();
    while (base.endsWith(QLatin1Char('.')))
        base.chop(1);
    if (base.isEmpty())
        base = tr("Untitled Film");
    const QDir dir(parent);
    QString candidate = dir.filePath(base);
    for (int n = 2; QFileInfo::exists(candidate); ++n)
        candidate = dir.filePath(QStringLiteral("%1 %2").arg(base).arg(n));
    return QDir::cleanPath(candidate);
}

bool Director::newProject(const QString &parentFolder, const QString &name)
{
    const QString parent = pathFromUrl(parentFolder);
    if (parent.isEmpty()) {
        setError(tr("Choose where to put the project."));
        return false;
    }
    if (!QDir().mkpath(parent)) {
        setError(tr("Cannot create folder %1").arg(parent));
        return false;
    }
    QSettings().setValue(QStringLiteral("projectsLocation"), QDir::cleanPath(QFileInfo(parent).absoluteFilePath()));
    emit projectsLocationChanged();
    return createProjectAt(projectFolderFor(parent, name), name.trimmed().isEmpty() ? tr("Untitled Film") : name.trimmed());
}

bool Director::createProjectAt(const QString &dir, const QString &name)
{
    QString err;
    if (!m_project->create(dir, name, &err)) {
        setError(err);
        return false;
    }
    openedProject();
    return true;
}

bool Director::openProject(const QString &folder)
{
    QString dir = pathFromUrl(folder);
    if (QFileInfo(dir).isFile())
        dir = QFileInfo(dir).absolutePath();
    QString err;
    if (!m_project->open(dir, &err)) {
        setError(err);
        return false;
    }
    openedProject();
    return true;
}

void Director::openedProject()
{
    const QString root = m_project->root();
    m_templates->setProjectRoot(root);
    m_jobs->setStore(QDir(root).filePath(QStringLiteral(".director/jobs.json")),
                     QDir(root).filePath(QStringLiteral(".director/downloads")));
    m_chat->setHistoryFile(QDir(root).filePath(QStringLiteral("chat/history.jsonl")));
    QString chatModel = defaultModel(Cap::Chat);
    m_chat->setModel(chatModel);
    m_currentScene.clear();
    addRecent(root);
    setError({});
    ++m_revision;
    emit projectChanged();
    emit currentSceneChanged();
}

void Director::closeProject()
{
    if (m_project->isOpen())
        addRecent(m_project->root());
    m_chat->setHistoryFile({});
    m_jobs->setStore({}, {});
    m_templates->setProjectRoot({});
    m_project->close();
}

QString Director::thumbnail(const QString &videoRel, int)
{
    if (videoRel.isEmpty() || !m_project->isOpen())
        return {};
    const QString abs = m_project->abs(videoRel);
    const QFileInfo fi(abs);
    if (!fi.exists())
        return {};
    const QByteArray key = QCryptographicHash::hash((abs + QString::number(fi.lastModified().toMSecsSinceEpoch())).toUtf8(),
                                                    QCryptographicHash::Md5).toHex();
    const QString out = m_project->abs(QStringLiteral(".director/thumbs/%1.png").arg(QString::fromLatin1(key)));
    if (QFileInfo::exists(out))
        return QUrl::fromLocalFile(out).toString();
    if (m_thumbPending.contains(out) || m_thumbFailed.contains(out) || !MediaService::available())
        return {};
    m_thumbPending.insert(out);
    MediaTask *t = m_media->run({QStringLiteral("-ss"), QStringLiteral("0.4"), QStringLiteral("-i"), abs,
                                 QStringLiteral("-frames:v"), QStringLiteral("1"), QStringLiteral("-vf"), QStringLiteral("scale=480:-2"), out},
                                out);
    connect(t, &MediaTask::finished, this, [this, t, out, abs](bool ok, const QString &) {
        t->deleteLater();
        m_thumbPending.remove(out);
        if (!ok && !QFileInfo::exists(out)) {
            // Very short clips have no frame at 0.4 s: try the first frame once, asynchronously.
            MediaTask *retry = m_media->run({QStringLiteral("-i"), abs, QStringLiteral("-frames:v"), QStringLiteral("1"),
                                             QStringLiteral("-vf"), QStringLiteral("scale=480:-2"), out}, out);
            m_thumbPending.insert(out);
            connect(retry, &MediaTask::finished, this, [this, retry, out](bool ok2, const QString &) {
                retry->deleteLater();
                m_thumbPending.remove(out);
                if (!ok2)
                    m_thumbFailed.insert(out); // never retried: avoids an endless ffmpeg loop
                ++m_thumbRevision;
                emit thumbnailsChanged();
            });
            return;
        }
        ++m_thumbRevision;
        emit thumbnailsChanged();
    });
    return {};
}

QVariantMap Director::probe(const QString &rel) const
{
    return m_media->probe(m_project->abs(rel)).toJson().toVariantMap();
}

void Director::revealInFileManager(const QString &rel) const
{
    const QString abs = rel.isEmpty() ? m_project->root() : m_project->abs(rel);
    const QFileInfo fi(abs);
    QDesktopServices::openUrl(QUrl::fromLocalFile(fi.isDir() ? abs : fi.absolutePath()));
}

void Director::setProjectSetting(const QString &key, const QVariant &value)
{
    if (!m_project->isOpen() || key == QLatin1String("schemaVersion") || key == QLatin1String("defaults"))
        return;
    auto meta = m_project->meta();
    meta.insert(key, QJsonValue::fromVariant(value));
    m_project->setMeta(meta);
}

// ===================================================================== vibe

// Renames the project (its display name; the folder keeps its name).
void Director::setProjectName(const QString &name)
{
    const QString n = name.trimmed();
    if (!m_project->isOpen() || n.isEmpty() || n == m_project->name())
        return;
    auto meta = m_project->meta();
    meta.insert(QStringLiteral("name"), n);
    m_project->setMeta(meta);
    m_project->setStepLabel(tr("Rename project"));
    emit recentProjectsChanged();
}

void Director::setVibeText(const QString &text)
{
    auto v = m_project->vibe();
    if (v.value(QStringLiteral("text")).toString() == text)
        return;
    v.insert(QStringLiteral("text"), text);
    m_project->setVibe(v);
}

void Director::addVibeRef(const QString &fileUrl)
{
    const QString rel = m_project->importFile(pathFromUrl(fileUrl), QStringLiteral("vibe/refs"));
    if (rel.isEmpty()) {
        setError(m_project->lastError());
        return;
    }
    auto v = m_project->vibe();
    auto refs = v.value(QStringLiteral("refs")).toArray();
    refs.append(rel);
    v.insert(QStringLiteral("refs"), refs);
    m_project->setVibe(v);
}

void Director::removeVibeRef(const QString &rel)
{
    auto v = m_project->vibe();
    auto refs = toStringList(v.value(QStringLiteral("refs")).toArray());
    if (refs.removeAll(rel) == 0)
        return;
    m_project->removeContained(rel);
    v.insert(QStringLiteral("refs"), toJsonArray(refs));
    m_project->setVibe(v);
}

// ===================================================================== models

QString Director::resolveModel(const QString &capability, const QString &explicitKey) const
{
    return explicitKey.isEmpty() ? defaultModel(capability) : explicitKey;
}

ModelLimits Director::limitsFor(const QString &modelKey) const
{
    const ModelInfo m = m_registry->model(modelKey);
    ModelLimits l;
    l.maxRefImages = m.caps.isEmpty() ? 4 : m.maxRefImages;
    l.acceptsRefVideo = m.acceptsRefVideo;
    l.firstFrame = m.firstFrame;
    l.lastFrame = m.lastFrame;
    return l;
}

QVariantList Director::modelsFor(const QString &capability) const
{
    QVariantList out;
    for (const auto &m : m_registry->modelsFor(capability)) {
        auto v = m.toJson().toVariantMap();
        const Provider *p = m_registry->provider(m.provider);
        v.insert(QStringLiteral("ready"), p && p->ready());
        v.insert(QStringLiteral("providerName"), p ? p->name() : m.provider);
        out << v;
    }
    return out;
}

QVariantMap Director::modelInfo(const QString &key) const
{
    auto v = m_registry->model(key).toJson().toVariantMap();
    const Provider *p = m_registry->provider(m_registry->model(key).provider);
    v.insert(QStringLiteral("ready"), p && p->ready());
    v.insert(QStringLiteral("providerName"), p ? p->name() : QString());
    return v;
}

int Director::fitDuration(const QString &modelKey, int seconds) const
{
    return m_registry->model(modelKey).fitDuration(seconds);
}

int Director::maxDuration(const QString &modelKey) const
{
    const auto d = m_registry->model(modelKey).durations;
    return d.isEmpty() ? 15 : *std::max_element(d.begin(), d.end());
}

QString Director::defaultModel(const QString &capability) const
{
    if (m_project->isOpen()) {
        const QString k = m_project->defaultModel(capability);
        if (!k.isEmpty())
            return k;
    }
    const QString app = QSettings().value(QStringLiteral("defaults/") + capability).toString();
    if (!app.isEmpty())
        return app;
    return m_registry->suggest(capability);
}

void Director::setDefaultModel(const QString &capability, const QString &key, bool projectOnly)
{
    if (projectOnly && m_project->isOpen()) {
        m_project->setDefaultModel(capability, key);
    } else {
        QSettings().setValue(QStringLiteral("defaults/") + capability, key);
        if (m_project->isOpen() && !m_project->defaultModel(capability).isEmpty())
            m_project->setDefaultModel(capability, QString());
    }
    if (capability == Cap::Chat)
        m_chat->setModel(defaultModel(Cap::Chat));
    ++m_providersRevision;
    emit providersChanged();
}

QVariantList Director::voicesFor(const QString &modelKey) const
{
    const auto [pid, mid] = splitModelKey(modelKey);
    const Provider *p = m_registry->provider(pid);
    return p ? p->voices().toVariantList() : QVariantList();
}

void Director::setApiKey(const QString &providerId, const QString &key)
{
    Provider *p = m_registry->provider(providerId);
    if (!p)
        return;
    m_secrets->set(p->keyName(), key);
    ++m_providersRevision;
    emit providersChanged();
    emit toast(key.trimmed().isEmpty() ? tr("%1 key removed.").arg(p->name()) : tr("%1 key saved.").arg(p->name()),
               QStringLiteral("success"));
    p->refreshModels();
    p->refreshVoices();
}

bool Director::hasApiKey(const QString &providerId) const
{
    const Provider *p = m_registry->provider(providerId);
    return p && m_secrets->has(p->keyName());
}

void Director::refreshModels() { m_registry->refreshAll(); }

bool Director::addCustomProvider(const QString &name, const QString &baseUrl, bool needsKey)
{
    OpenAICompatProvider::Config c;
    c.name = name.trimmed();
    c.baseUrl = baseUrl.trimmed();
    c.needsKey = needsKey;
    if (!m_registry->addCustomProvider(c)) {
        setError(tr("Could not add the provider: check the name and base URL."));
        return false;
    }
    m_secrets->load(m_registry->keyNames());
    return true;
}

void Director::removeCustomProvider(const QString &id)
{
    for (Job *j : m_jobs->jobs())
        if (j->provider == id && j->isActive())
            m_jobs->cancel(j->id);
    m_registry->removeCustomProvider(id);
}

bool Director::addCustomModel(const QString &providerId, const QString &modelId, const QStringList &caps,
                              int maxRefImages, bool acceptsRefVideo)
{
    ModelInfo m;
    m.provider = providerId;
    m.id = modelId.trimmed();
    m.name = m.id;
    m.caps = caps;
    m.maxRefImages = maxRefImages;
    m.acceptsRefVideo = acceptsRefVideo;
    m.custom = true;
    if (!m_registry->addCustomModel(providerId, m)) {
        setError(tr("Could not add the model."));
        return false;
    }
    return true;
}

void Director::removeCustomModel(const QString &providerId, const QString &modelId)
{
    m_registry->removeCustomModel(providerId, modelId);
}

// ===================================================================== templates

QStringList Director::templateNames() const { return TemplateStore::builtInNames(); }
QString Director::templateText(const QString &name) const { return m_templates->load(name); }
QString Director::templateSource(const QString &name) const { return m_templates->source(name); }

bool Director::saveTemplate(const QString &name, const QString &text, bool perProject)
{
    const bool ok = m_templates->saveOverride(name, text, perProject);
    if (!ok)
        setError(tr("Could not save the template."));
    else
        emit toast(tr("Template saved."), QStringLiteral("info"));
    ++m_revision;
    emit projectChanged();
    return ok;
}

void Director::resetTemplate(const QString &name, bool perProject)
{
    m_templates->resetOverride(name, perProject);
    ++m_revision;
    emit projectChanged();
}

// ===================================================================== generation plumbing

QVariantMap Director::bundleToVariant(const PromptBundle &b, const QString &modelKey) const
{
    QVariantList refs;
    for (int i = 0; i < b.refs.size(); ++i)
        refs << QVariantMap{{QStringLiteral("index"), i + 1},
                            {QStringLiteral("path"), b.refs[i].path},
                            {QStringLiteral("url"), url(b.refs[i].path)},
                            {QStringLiteral("role"), b.refs[i].role},
                            {QStringLiteral("label"), b.refs[i].label}};
    auto out = b.toJson().toVariantMap();
    out.insert(QStringLiteral("refs"), refs);
    out.insert(QStringLiteral("refVideoUrl"), url(b.refVideo));
    out.insert(QStringLiteral("model"), modelKey);
    out.insert(QStringLiteral("modelInfo"), modelInfo(modelKey));
    return out;
}

QString Director::submit(const QString &modelKey, const QString &capability, const QString &label,
                         const PromptBundle &bundle, const QJsonObject &params, const QJsonObject &target)
{
    if (!m_project->isOpen()) {
        setError(tr("Open a project first."));
        return {};
    }
    const auto [pid, mid] = splitModelKey(modelKey);
    Provider *p = m_registry->provider(pid);
    if (!p || mid.isEmpty()) {
        setError(tr("Choose a model for %1 first (Preferences → Default models).").arg(capability));
        return {};
    }
    if (!p->ready()) {
        setError(tr("Add an API key for %1 in Preferences → Providers.").arg(p->name()));
        return {};
    }
    auto *job = new Job();
    job->provider = pid;
    job->model = mid;
    job->label = label;
    // Only files inside the project are ever uploaded: project JSON may come from someone else.
    QJsonArray refs;
    for (const auto &r : bundle.refs) {
        const QString path = m_project->containedAbs(r.path);
        if (path.isEmpty())
            emit toast(tr("Skipped reference outside the project: %1").arg(r.path), QStringLiteral("warning"));
        else
            refs.append(path);
    }
    const QString refVideo = m_project->containedAbs(bundle.refVideo);
    if (!bundle.refVideo.isEmpty() && refVideo.isEmpty()) {
        delete job;
        setError(tr("The reference video is outside the project folder."));
        return {};
    }
    job->request = {{QStringLiteral("capability"), capability},
                    {QStringLiteral("prompt"), bundle.text},
                    {QStringLiteral("refs"), refs},
                    {QStringLiteral("refVideo"), refVideo},
                    {QStringLiteral("refVideoRole"), bundle.refVideoRole},
                    {QStringLiteral("params"), params},
                    {QStringLiteral("bundle"), bundle.toJson()}};
    job->target = target;
    const QString id = m_jobs->submit(job);
    emit toast(tr("Started: %1").arg(label), QStringLiteral("info"));
    return id;
}

QString Director::appendHistory(QJsonObject &obj, const QString &srcAbs, const QString &relDir, bool setAsSheet)
{
    const QString rel = m_project->importFile(srcAbs, relDir, true);
    if (rel.isEmpty())
        return {};
    auto history = obj.value(QStringLiteral("history")).toArray();
    history.append(rel);
    obj.insert(QStringLiteral("history"), history);
    if (setAsSheet || obj.value(QStringLiteral("sheet")).toString().isEmpty())
        obj.insert(QStringLiteral("sheet"), rel);
    return rel;
}

QVariantList Director::balances() const
{
    QSettings settings;
    QVariantList out;
    for (Provider *p : m_registry->providers()) {
        if (p->id() == QLatin1String("mock") || !p->needsKey() || !p->ready())
            continue;
        QVariantMap m{{QStringLiteral("id"), p->id()},
                      {QStringLiteral("name"), p->name()},
                      {QStringLiteral("supported"), p->reportsBalance()},
                      {QStringLiteral("uses"), settings.value(QStringLiteral("providerUsage/") + p->id(), 0).toInt()},
                      {QStringLiteral("loading"), m_balanceLoading.contains(p->id())}};
        const auto b = m_balances.value(p->id());
        for (auto it = b.begin(); it != b.end(); ++it)
            m.insert(it.key(), it.value().toVariant());
        out << m;
    }
    // Most used first; services that report a balance before those that cannot.
    std::stable_sort(out.begin(), out.end(), [](const QVariant &a, const QVariant &b) {
        const auto x = a.toMap(), y = b.toMap();
        if (x.value(QStringLiteral("uses")).toInt() != y.value(QStringLiteral("uses")).toInt())
            return x.value(QStringLiteral("uses")).toInt() > y.value(QStringLiteral("uses")).toInt();
        return x.value(QStringLiteral("supported")).toBool() && !y.value(QStringLiteral("supported")).toBool();
    });
    return out;
}

void Director::refreshBalances()
{
    for (Provider *p : m_registry->providers()) {
        if (!p->reportsBalance() || !p->ready() || m_balanceLoading.contains(p->id()))
            continue;
        const QString id = p->id();
        m_balanceLoading.insert(id);
        QPointer<Director> self(this);
        p->fetchBalance([self, id](const QJsonObject &result) {
            if (!self)
                return;
            self->m_balanceLoading.remove(id);
            QJsonObject r = result;
            r.insert(QStringLiteral("updated"), QDateTime::currentDateTime().toString(Qt::ISODate));
            // Keep the last good balance if a refresh fails.
            if (r.contains(QStringLiteral("error")) && self->m_balances.value(id).contains(QStringLiteral("text"))) {
                QJsonObject kept = self->m_balances.value(id);
                kept.insert(QStringLiteral("error"), r.value(QStringLiteral("error")));
                r = kept;
            }
            self->m_balances.insert(id, r);
            emit self->balancesChanged();
        });
    }
    emit balancesChanged();
}

QVariantMap Director::revealJob(const QString &jobId)
{
    Job *job = m_jobs->job(jobId);
    if (!job || !m_project->isOpen())
        return {};
    const auto t = job->target;
    const QString type = t.value(QStringLiteral("type")).toString();
    const QString scene = t.value(QStringLiteral("scene")).toString();

    if (type == QLatin1String("characterSheet") || type == QLatin1String("outfitSheet")) {
        const QString c = t.value(QStringLiteral("character")).toString();
        if (m_project->character(c).isEmpty())
            return {};
        return {{QStringLiteral("section"), QStringLiteral("characters")}, {QStringLiteral("character"), c}};
    }
    if (type == QLatin1String("locationRef")) {
        const QString l = t.value(QStringLiteral("location")).toString();
        if (m_project->location(l).isEmpty())
            return {};
        return {{QStringLiteral("section"), QStringLiteral("locations")}, {QStringLiteral("location"), l}};
    }
    if (scene.isEmpty() || m_project->scene(scene).isEmpty())
        return {};
    QVariantMap out{{QStringLiteral("section"), QStringLiteral("scenes")}, {QStringLiteral("scene"), scene}};
    setCurrentScene(scene);

    if (type == QLatin1String("editSection")) {
        const QString edit = t.value(QStringLiteral("edit")).toString();
        if (!m_project->edit(scene, edit).isEmpty())
            out.insert(QStringLiteral("edit"), edit);
        return out;
    }
    if (type == QLatin1String("take")) {
        // The take this job made, else (still running) the cut it is for.
        QString take;
        for (const auto &v : m_project->scene(scene).value(QStringLiteral("takes")).toArray())
            if (v.toObject().value(QStringLiteral("jobId")).toString() == jobId)
                take = v.toObject().value(QStringLiteral("id")).toString();
        if (!take.isEmpty()) {
            chooseTake(scene, take, true);
            out.insert(QStringLiteral("take"), take);
        } else if (const QString cut = t.value(QStringLiteral("cut")).toString(); !cut.isEmpty()
                   && !SceneCuts::find(SceneCuts::materialize(m_project->scene(scene)), cut).isEmpty()) {
            selectCut(scene, cut);
        }
    }
    return out;
}

void Director::onJobFinished(Job *job)
{
    emit jobCompleted(job->id, job->status() == Job::Status::Succeeded);
    if (job->status() == Job::Status::Succeeded && !job->provider.isEmpty()) {
        // Counts which services are used most, for the balance meter.
        QSettings settings;
        const QString key = QStringLiteral("providerUsage/") + job->provider;
        settings.setValue(key, settings.value(key, 0).toInt() + 1);
    }
    if (job->status() == Job::Status::Failed) {
        emit toast(tr("%1 failed: %2").arg(job->label, job->error()), QStringLiteral("error"));
        return;
    }
    if (job->status() != Job::Status::Succeeded || !m_project->isOpen())
        return;
    // Only apply results that belong to the open project.
    if (m_project->containedAbs(job->outputDir).isEmpty())
        return;
    const auto t = job->target;
    const QString type = t.value(QStringLiteral("type")).toString();
    const QStringList outputs = job->outputs();
    const QString first = outputs.value(0);

    if (type == QLatin1String("transcribe")) {
        emit transcriptionReady(t.value(QStringLiteral("field")).toString(), job->result().value(QStringLiteral("text")).toString());
        return;
    }
    if (first.isEmpty()) {
        emit toast(tr("%1 finished without a file.").arg(job->label), QStringLiteral("warning"));
        return;
    }
    if (type == QLatin1String("characterSheet")) {
        const QString c = t.value(QStringLiteral("character")).toString();
        auto ch = m_project->character(c);
        if (ch.isEmpty())
            return;
        for (const QString &o : outputs)
            appendHistory(ch, o, QStringLiteral("characters/%1/history").arg(c), false);
        m_project->saveCharacter(ch);
    } else if (type == QLatin1String("outfitSheet")) {
        const QString c = t.value(QStringLiteral("character")).toString();
        const QString o = t.value(QStringLiteral("outfit")).toString();
        auto of = m_project->outfit(c, o);
        if (of.isEmpty())
            return;
        for (const QString &out : outputs)
            appendHistory(of, out, QStringLiteral("characters/%1/outfits/%2/history").arg(c, o), false);
        m_project->saveOutfit(c, of);
    } else if (type == QLatin1String("locationRef")) {
        const QString l = t.value(QStringLiteral("location")).toString();
        auto loc = m_project->location(l);
        if (loc.isEmpty())
            return;
        auto refs = loc.value(QStringLiteral("refs")).toArray();
        for (const QString &out : outputs) {
            const QString rel = m_project->importFile(out, QStringLiteral("locations/%1/refs").arg(l), true);
            if (!rel.isEmpty())
                refs.append(rel);
        }
        loc.insert(QStringLiteral("refs"), refs);
        m_project->saveLocation(loc);
    } else if (type == QLatin1String("take")) {
        const QString scene = t.value(QStringLiteral("scene")).toString();
        if (m_project->scene(scene).isEmpty())
            return;
        const ProbeInfo info = m_media->probe(first);
        const QJsonObject bundle = job->request.value(QStringLiteral("bundle")).toObject();
        QJsonObject sidecar{{QStringLiteral("prompt"), bundle},
                            {QStringLiteral("provider"), job->provider},
                            {QStringLiteral("model"), job->model},
                            {QStringLiteral("capability"), job->capability()},
                            {QStringLiteral("params"), job->params()},
                            {QStringLiteral("jobId"), job->id},
                            {QStringLiteral("parentTake"), t.value(QStringLiteral("parentTake"))},
                            {QStringLiteral("edit"), t.value(QStringLiteral("edit"))},
                            {QStringLiteral("duration"), info.duration},
                            {QStringLiteral("width"), info.width},
                            {QStringLiteral("height"), info.height},
                            {QStringLiteral("in"), 0.0},
                            {QStringLiteral("out"), -1.0}};
        if (job->state.contains(QStringLiteral("remoteJobId")))
            sidecar.insert(QStringLiteral("remoteJobId"), job->state.value(QStringLiteral("remoteJobId")));
        if (t.contains(QStringLiteral("extends")))
            sidecar.insert(QStringLiteral("extends"), t.value(QStringLiteral("extends")));
        m_project->setStepLabel(tr("New take"));
        const QString extended = t.value(QStringLiteral("extends")).toString();
        if (!extended.isEmpty()) {
            // A continuation is the next shot: a new cut right after the one it continues.
            auto s = SceneCuts::materialize(m_project->scene(scene));
            const QString from = SceneCuts::of(s, m_project->take(scene, extended));
            QJsonArray cuts = s.value(QStringLiteral("cuts")).toArray();
            const QString cutId = SceneCuts::newId(cuts);
            const QString fromTitle = SceneCuts::find(s, from).value(QStringLiteral("title")).toString();
            cuts.insert(SceneCuts::indexOf(cuts, from) + 1,
                        QJsonObject{{QStringLiteral("id"), cutId},
                                    {QStringLiteral("title"), fromTitle.isEmpty() ? tr("Continued") : tr("%1 (continued)").arg(fromTitle)},
                                    {QStringLiteral("description"), t.value(QStringLiteral("instruction")).toString()},
                                    {QStringLiteral("params"), QJsonObject()},
                                    {QStringLiteral("selectedTake"), QString()}});
            s.insert(QStringLiteral("cuts"), cuts);
            m_project->saveScene(s);
            sidecar.insert(QStringLiteral("cut"), cutId);
        } else if (!t.value(QStringLiteral("cut")).toString().isEmpty()) {
            sidecar.insert(QStringLiteral("cut"), t.value(QStringLiteral("cut")));
        }
        const QString id = m_project->addTake(scene, first, sidecar);
        if (!id.isEmpty() && !extended.isEmpty() && !Cut::isImplicit(m_project->scene(scene))) {
            // Put the continuation right after the clip it continues.
            QJsonArray clips = materializedClips(scene);
            QString after;
            for (const auto &c : clips)
                if (c.toObject().value(QStringLiteral("take")).toString() == extended)
                    after = c.toObject().value(QStringLiteral("id")).toString();
            clips = Cut::insertAfter(clips, after, Cut::makeClip(id));
            auto s = m_project->scene(scene);
            s.insert(QStringLiteral("clips"), clips);
            m_project->saveScene(s);
        }
        if (!id.isEmpty() && t.value(QStringLiteral("select")).toBool(true))
            chooseTake(scene, id, false); // shown if its cut is the one being worked on
    } else if (type == QLatin1String("editSection")) {
        // Held on the edit for review; approveEdit stitches it into the take.
        const QString scene = t.value(QStringLiteral("scene")).toString();
        const QString edit = t.value(QStringLiteral("edit")).toString();
        auto e = m_project->edit(scene, edit);
        if (e.isEmpty())
            return;
        const QString rel = m_project->importFile(first, QStringLiteral("scenes/%1/edits").arg(scene), true, edit + QStringLiteral("-result"));
        if (rel.isEmpty())
            return;
        const QJsonObject bundle = job->request.value(QStringLiteral("bundle")).toObject();
        e.insert(QStringLiteral("result"),
                 QJsonObject{{QStringLiteral("video"), rel},
                             {QStringLiteral("in"), t.value(QStringLiteral("sectionIn"))},
                             {QStringLiteral("out"), t.value(QStringLiteral("sectionOut"))},
                             {QStringLiteral("length"), m_media->probe(m_project->abs(rel)).duration},
                             {QStringLiteral("sidecar"), QJsonObject{{QStringLiteral("prompt"), bundle},
                                                                     {QStringLiteral("provider"), job->provider},
                                                                     {QStringLiteral("model"), job->model},
                                                                     {QStringLiteral("capability"), job->capability()},
                                                                     {QStringLiteral("params"), job->params()},
                                                                     {QStringLiteral("jobId"), job->id}}}});
        e.remove(QStringLiteral("approved"));
        m_project->setStepLabel(tr("Edit result"));
        m_project->saveEdit(scene, e);
        emit toast(tr("%1 is ready: review it in the graybox editor and approve to stitch it in.").arg(job->label), QStringLiteral("success"));
        return;
    } else if (type == QLatin1String("voice")) {
        const QString scene = t.value(QStringLiteral("scene")).toString();
        const int index = t.value(QStringLiteral("index")).toInt(-1);
        auto s = m_project->scene(scene);
        auto dialogue = s.value(QStringLiteral("dialogue")).toArray();
        if (index < 0 || index >= dialogue.size())
            return;
        const QString rel = m_project->importFile(first, QStringLiteral("audio/voice"), true,
                                                  QStringLiteral("%1-line-%2").arg(scene).arg(index + 1));
        auto line = dialogue[index].toObject();
        line.insert(QStringLiteral("audio"), rel);
        dialogue[index] = line;
        s.insert(QStringLiteral("dialogue"), dialogue);
        m_project->saveScene(s);
    }
    emit toast(tr("Finished: %1").arg(job->label), QStringLiteral("success"));
}

// ===================================================================== characters

QString Director::addCharacter(const QString &name)
{
    if (name.trimmed().isEmpty())
        return {};
    return m_project->addCharacter(name.trimmed());
}

void Director::updateCharacter(const QString &slug, const QVariantMap &fields)
{
    auto c = m_project->character(slug);
    if (c.isEmpty())
        return;
    merge(c, fields, {kName, QStringLiteral("description"), QStringLiteral("aliases"), QStringLiteral("voice"), QStringLiteral("notes")});
    m_project->saveCharacter(c);
}

void Director::removeCharacter(const QString &slug) { m_project->removeCharacter(slug); }

QVariantMap Director::composeCharacterSheet(const QString &slug, const QString &modelKey)
{
    const QString key = resolveModel(Cap::Image, modelKey);
    PromptComposer composer(*m_project, *m_templates);
    return bundleToVariant(composer.composeCharacterSheet(slug, limitsFor(key)), key);
}

QString Director::generateCharacterSheet(const QString &slug, const QString &modelKey, const QString &promptOverride)
{
    const QString key = resolveModel(Cap::Image, modelKey);
    PromptComposer composer(*m_project, *m_templates);
    PromptBundle b = composer.composeCharacterSheet(slug, limitsFor(key));
    if (!promptOverride.trimmed().isEmpty())
        b.text = promptOverride;
    const QString name = m_project->character(slug).value(kName).toString();
    return submit(key, b.refs.isEmpty() ? Cap::Image : Cap::ImageEdit, tr("Character sheet: %1").arg(name), b,
                  {{QStringLiteral("aspectRatio"), QStringLiteral("16:9")}},
                  {{QStringLiteral("type"), QStringLiteral("characterSheet")}, {QStringLiteral("character"), slug}});
}

void Director::setCharacterSheet(const QString &slug, const QString &rel)
{
    auto c = m_project->character(slug);
    if (c.isEmpty())
        return;
    c.insert(QStringLiteral("sheet"), rel);
    m_project->saveCharacter(c);
}

void Director::importCharacterSheet(const QString &slug, const QString &fileUrl)
{
    auto c = m_project->character(slug);
    if (c.isEmpty())
        return;
    const QString rel = m_project->importFile(pathFromUrl(fileUrl), QStringLiteral("characters/%1/history").arg(slug));
    if (rel.isEmpty()) {
        setError(m_project->lastError());
        return;
    }
    auto history = c.value(QStringLiteral("history")).toArray();
    history.append(rel);
    c.insert(QStringLiteral("history"), history);
    c.insert(QStringLiteral("sheet"), rel);
    m_project->saveCharacter(c);
}

void Director::addCharacterInspiration(const QString &slug, const QString &fileUrl)
{
    auto c = m_project->character(slug);
    if (c.isEmpty())
        return;
    const QString rel = m_project->importFile(pathFromUrl(fileUrl), QStringLiteral("characters/%1/inspiration").arg(slug));
    if (rel.isEmpty())
        return;
    auto insp = c.value(QStringLiteral("inspiration")).toArray();
    insp.append(rel);
    c.insert(QStringLiteral("inspiration"), insp);
    m_project->saveCharacter(c);
}

void Director::removeCharacterImage(const QString &slug, const QString &rel)
{
    auto c = m_project->character(slug);
    if (c.isEmpty())
        return;
    if (!toStringList(c.value(QStringLiteral("history")).toArray()).contains(rel)
        && !toStringList(c.value(QStringLiteral("inspiration")).toArray()).contains(rel))
        return;
    for (const char *k : {"history", "inspiration"}) {
        auto list = toStringList(c.value(QLatin1String(k)).toArray());
        list.removeAll(rel);
        c.insert(QLatin1String(k), toJsonArray(list));
    }
    if (c.value(QStringLiteral("sheet")).toString() == rel) {
        const auto h = c.value(QStringLiteral("history")).toArray();
        c.insert(QStringLiteral("sheet"), h.isEmpty() ? QString() : h.last().toString());
    }
    m_project->removeContained(rel);
    m_project->saveCharacter(c);
}

QString Director::addOutfit(const QString &character, const QString &name, const QString &prompt)
{
    if (name.trimmed().isEmpty())
        return {};
    return m_project->addOutfit(character, name.trimmed(), prompt);
}

void Director::updateOutfit(const QString &character, const QString &slug, const QVariantMap &fields)
{
    auto o = m_project->outfit(character, slug);
    if (o.isEmpty())
        return;
    merge(o, fields, {kName, QStringLiteral("prompt")});
    m_project->saveOutfit(character, o);
}

void Director::removeOutfit(const QString &character, const QString &slug) { m_project->removeOutfit(character, slug); }

QVariantMap Director::composeOutfitSheet(const QString &character, const QString &outfit, const QString &modelKey)
{
    const QString key = resolveModel(Cap::ImageEdit, modelKey);
    PromptComposer composer(*m_project, *m_templates);
    return bundleToVariant(composer.composeOutfit(character, outfit, limitsFor(key)), key);
}

QString Director::generateOutfitSheet(const QString &character, const QString &outfit, const QString &modelKey,
                                      const QString &promptOverride)
{
    const QString key = resolveModel(Cap::ImageEdit, modelKey);
    PromptComposer composer(*m_project, *m_templates);
    PromptBundle b = composer.composeOutfit(character, outfit, limitsFor(key));
    if (b.refs.isEmpty()) {
        setError(tr("Give the character a base sheet first: outfits are edits of it."));
        return {};
    }
    if (!promptOverride.trimmed().isEmpty())
        b.text = promptOverride;
    const QString label = tr("Outfit: %1 – %2").arg(m_project->character(character).value(kName).toString(),
                                                     m_project->outfit(character, outfit).value(kName).toString());
    return submit(key, Cap::ImageEdit, label, b, {{QStringLiteral("aspectRatio"), QStringLiteral("16:9")}},
                  {{QStringLiteral("type"), QStringLiteral("outfitSheet")}, {QStringLiteral("character"), character}, {QStringLiteral("outfit"), outfit}});
}

void Director::setOutfitSheet(const QString &character, const QString &outfit, const QString &rel)
{
    auto o = m_project->outfit(character, outfit);
    if (o.isEmpty())
        return;
    o.insert(QStringLiteral("sheet"), rel);
    m_project->saveOutfit(character, o);
}

void Director::importOutfitSheet(const QString &character, const QString &outfit, const QString &fileUrl)
{
    auto o = m_project->outfit(character, outfit);
    if (o.isEmpty())
        return;
    const QString rel = m_project->importFile(pathFromUrl(fileUrl), QStringLiteral("characters/%1/outfits/%2/history").arg(character, outfit));
    if (rel.isEmpty()) {
        setError(m_project->lastError());
        return;
    }
    auto history = o.value(QStringLiteral("history")).toArray();
    history.append(rel);
    o.insert(QStringLiteral("history"), history);
    o.insert(QStringLiteral("sheet"), rel);
    m_project->saveOutfit(character, o);
}

void Director::removeOutfitImage(const QString &character, const QString &outfit, const QString &rel)
{
    auto o = m_project->outfit(character, outfit);
    if (o.isEmpty())
        return;
    auto list = toStringList(o.value(QStringLiteral("history")).toArray());
    if (list.removeAll(rel) == 0)
        return;
    o.insert(QStringLiteral("history"), toJsonArray(list));
    if (o.value(QStringLiteral("sheet")).toString() == rel)
        o.insert(QStringLiteral("sheet"), list.isEmpty() ? QString() : list.last());
    m_project->removeContained(rel);
    m_project->saveOutfit(character, o);
}

// ===================================================================== locations

QString Director::addLocation(const QString &name)
{
    if (name.trimmed().isEmpty())
        return {};
    return m_project->addLocation(name.trimmed());
}

void Director::updateLocation(const QString &slug, const QVariantMap &fields)
{
    auto l = m_project->location(slug);
    if (l.isEmpty())
        return;
    merge(l, fields, {kName, QStringLiteral("description")});
    m_project->saveLocation(l);
}

void Director::removeLocation(const QString &slug) { m_project->removeLocation(slug); }

QVariantMap Director::composeLocationImage(const QString &slug, const QString &modelKey)
{
    const QString key = resolveModel(Cap::Image, modelKey);
    PromptComposer composer(*m_project, *m_templates);
    return bundleToVariant(composer.composeLocation(slug, limitsFor(key)), key);
}

QString Director::generateLocationImage(const QString &slug, const QString &modelKey, const QString &promptOverride)
{
    const QString key = resolveModel(Cap::Image, modelKey);
    PromptComposer composer(*m_project, *m_templates);
    PromptBundle b = composer.composeLocation(slug, limitsFor(key));
    if (!promptOverride.trimmed().isEmpty())
        b.text = promptOverride;
    return submit(key, b.refs.isEmpty() ? Cap::Image : Cap::ImageEdit,
                  tr("Location: %1").arg(m_project->location(slug).value(kName).toString()), b,
                  {{QStringLiteral("aspectRatio"), m_project->meta().value(QStringLiteral("aspectRatio")).toString(QStringLiteral("16:9"))}},
                  {{QStringLiteral("type"), QStringLiteral("locationRef")}, {QStringLiteral("location"), slug}});
}

void Director::importLocationRef(const QString &slug, const QString &fileUrl)
{
    auto l = m_project->location(slug);
    if (l.isEmpty())
        return;
    const QString rel = m_project->importFile(pathFromUrl(fileUrl), QStringLiteral("locations/%1/refs").arg(slug));
    if (rel.isEmpty()) {
        setError(m_project->lastError());
        return;
    }
    auto refs = l.value(QStringLiteral("refs")).toArray();
    refs.append(rel);
    l.insert(QStringLiteral("refs"), refs);
    m_project->saveLocation(l);
}

void Director::removeLocationRef(const QString &slug, const QString &rel)
{
    auto l = m_project->location(slug);
    if (l.isEmpty())
        return;
    auto refs = toStringList(l.value(QStringLiteral("refs")).toArray());
    if (refs.removeAll(rel) == 0)
        return;
    l.insert(QStringLiteral("refs"), toJsonArray(refs));
    m_project->removeContained(rel);
    m_project->saveLocation(l);
}

// ===================================================================== performances

QString Director::addPerformance(const QString &name, const QString &fileUrl)
{
    const QString path = pathFromUrl(fileUrl);
    const QString n = name.trimmed().isEmpty() ? QFileInfo(path).completeBaseName() : name.trimmed();
    const QString slug = m_project->addPerformance(n, path);
    if (slug.isEmpty()) {
        setError(m_project->lastError());
        return {};
    }
    auto p = m_project->performance(slug);
    const ProbeInfo info = m_media->probe(m_project->abs(p.value(QStringLiteral("video")).toString()));
    p.insert(QStringLiteral("duration"), info.duration);
    m_project->savePerformance(p);
    // Recordings made in-app live in .director/recordings; drop the temporary copy.
    const QString contained = m_project->containedAbs(path);
    if (!contained.isEmpty() && m_project->rel(contained).startsWith(QLatin1String(".director/recordings/")))
        QFile::remove(contained);
    return slug;
}

QString Director::newRecordingPath() const
{
    const QString rel = m_project->newFilePath(QStringLiteral(".director/recordings"), QStringLiteral("mp4"));
    return QUrl::fromLocalFile(m_project->abs(rel)).toString();
}

void Director::updatePerformance(const QString &slug, const QVariantMap &fields)
{
    auto p = m_project->performance(slug);
    if (p.isEmpty())
        return;
    merge(p, fields, {kName, QStringLiteral("in"), QStringLiteral("out"), QStringLiteral("character"), QStringLiteral("notes")});
    m_project->savePerformance(p);
}

void Director::removePerformance(const QString &slug) { m_project->removePerformance(slug); }

void Director::extractPerformanceFrames(const QString &slug, int count)
{
    auto p = m_project->performance(slug);
    if (p.isEmpty())
        return;
    const QString outRel = QStringLiteral("performances/%1/frames").arg(slug);
    QDir(m_project->abs(outRel)).removeRecursively();
    MediaTask *t = m_media->extractFrames(m_project->abs(p.value(QStringLiteral("video")).toString()), count,
                                          p.value(QStringLiteral("in")).toDouble(), p.value(QStringLiteral("out")).toDouble(-1),
                                          m_project->abs(outRel));
    const QString root = m_project->root();
    connect(t, &MediaTask::finished, this, [this, t, slug, outRel, root](bool ok, const QString &err) {
        t->deleteLater();
        if (m_project->root() != root)
            return;
        if (!ok) {
            setError(tr("Could not extract frames: %1").arg(err));
            return;
        }
        auto perf = m_project->performance(slug);
        QJsonArray frames;
        for (const QString &f : QDir(m_project->abs(outRel)).entryList({QStringLiteral("*.png")}, QDir::Files, QDir::Name))
            frames.append(outRel + QLatin1Char('/') + f);
        perf.insert(QStringLiteral("frames"), frames);
        m_project->savePerformance(perf);
        emit toast(tr("Extracted %1 pose frames.").arg(frames.size()), QStringLiteral("success"));
    });
}

// ===================================================================== scenes

QString Director::addScene(const QString &title)
{
    const QString t = title.trimmed().isEmpty() ? tr("Scene %1").arg(m_project->scenes().size() + 1) : title.trimmed();
    return m_project->addScene(t);
}

void Director::updateScene(const QString &slug, const QVariantMap &fields)
{
    auto s = m_project->scene(slug);
    if (s.isEmpty())
        return;
    merge(s, fields, {QStringLiteral("title"), QStringLiteral("description"), QStringLiteral("cast"), QStringLiteral("location"),
                      QStringLiteral("performances"), QStringLiteral("dialogue"), QStringLiteral("model"), QStringLiteral("params"),
                      QStringLiteral("vibeExtra"), QStringLiteral("template"), QStringLiteral("notes")});
    m_project->saveScene(s);
}

void Director::removeScene(const QString &slug)
{
    const QString title = m_project->scene(slug).value(QStringLiteral("title")).toString();
    // Show the neighbouring scene rather than an empty editor.
    QString next;
    if (m_currentScene == slug) {
        const auto list = m_project->scenes();
        for (int i = 0; i < list.size(); ++i)
            if (list[i].value(kSlug).toString() == slug) {
                if (i + 1 < list.size())
                    next = list[i + 1].value(kSlug).toString();
                else if (i > 0)
                    next = list[i - 1].value(kSlug).toString();
                break;
            }
    }
    m_project->setStepLabel(tr("Delete scene %1").arg(title));
    if (!m_project->removeScene(slug))
        return;
    if (m_currentScene == slug)
        setCurrentScene(next);
}

void Director::moveScene(const QString &slug, int index) { m_project->moveScene(slug, index); }

QVariantList Director::mentionSuggestions(const QString &prefix) const
{
    const QString p = prefix.startsWith(QLatin1Char('@')) ? prefix.mid(1).toLower() : prefix.toLower();
    QVariantList out;
    for (const auto &c : m_project->characters()) {
        const QString slug = c.value(kSlug).toString();
        const QString name = c.value(kName).toString();
        const QString tag = QString(name).remove(QLatin1Char(' '));
        if (p.isEmpty() || slug.startsWith(p) || name.toLower().startsWith(p) || tag.toLower().startsWith(p)) {
            out << QVariantMap{{QStringLiteral("label"), name}, {QStringLiteral("insert"), QLatin1Char('@') + tag}, {QStringLiteral("sheet"), url(c.value(QStringLiteral("sheet")).toString())}};
            for (const auto &ov : c.value(QStringLiteral("outfits")).toArray()) {
                const auto o = ov.toObject();
                out << QVariantMap{{QStringLiteral("label"), QStringLiteral("%1 · %2").arg(name, o.value(kName).toString())},
                                   {QStringLiteral("insert"), QStringLiteral("@%1:%2").arg(tag, o.value(kSlug).toString())},
                                   {QStringLiteral("sheet"), url(o.value(QStringLiteral("sheet")).toString())}};
            }
        }
    }
    return out;
}

QVariantList Director::resolveCast(const QString &scene) const
{
    PromptComposer composer(*m_project, *m_templates);
    return composer.resolveCast(sceneForCut(m_project->scene(scene), {})).toVariantList();
}

QJsonObject Director::sceneForCut(const QJsonObject &scene, const QString &cut) const
{
    // The scene as one cut sees it: the cut's shot description, and its params over the scene's.
    const QJsonObject c = SceneCuts::find(scene, cut.isEmpty() ? SceneCuts::current(scene) : cut);
    QJsonObject s = scene;
    s.insert(QStringLiteral("shot"), c.value(QStringLiteral("description")).toString());
    QJsonObject params = scene.value(QStringLiteral("params")).toObject();
    params.remove(QStringLiteral("firstFrame")); // frames belong to cuts
    params.remove(QStringLiteral("lastFrame"));
    const QJsonObject own = c.value(QStringLiteral("params")).toObject();
    for (auto it = own.begin(); it != own.end(); ++it)
        params.insert(it.key(), it.value());
    s.insert(QStringLiteral("params"), params);
    return s;
}

QVariantMap Director::composeScene(const QString &scene, const QString &modelKey, const QString &cut)
{
    const auto s = sceneForCut(m_project->scene(scene), cut);
    const QString key = resolveModel(Cap::Video, modelKey.isEmpty() ? s.value(QStringLiteral("model")).toString() : modelKey);
    PromptComposer composer(*m_project, *m_templates);
    return bundleToVariant(composer.composeScene(s, limitsFor(key)), key);
}

QString Director::generateTake(const QString &scene, const QString &modelKey, const QString &promptOverride, const QString &cutId)
{
    const auto whole = m_project->scene(scene);
    if (whole.isEmpty())
        return {};
    const QString cut = cutId.isEmpty() ? SceneCuts::current(whole) : cutId;
    const auto s = sceneForCut(whole, cut);
    const QString key = resolveModel(Cap::Video, modelKey.isEmpty() ? s.value(QStringLiteral("model")).toString() : modelKey);
    PromptComposer composer(*m_project, *m_templates);
    PromptBundle b = composer.composeScene(s, limitsFor(key));
    if (!promptOverride.trimmed().isEmpty())
        b.text = promptOverride;
    const ModelInfo m = m_registry->model(key);
    QString cap = Cap::Video;
    if (!m.has(Cap::Video) && m.has(Cap::MotionRef))
        cap = Cap::MotionRef;
    if (cap == Cap::MotionRef && b.refVideo.isEmpty()) {
        setError(tr("%1 needs a performance video: add one to the scene.").arg(m.name.isEmpty() ? m.id : m.name));
        return {};
    }
    QJsonObject params = s.value(QStringLiteral("params")).toObject();
    if (params.contains(QStringLiteral("duration")))
        params.insert(QStringLiteral("duration"), m.fitDuration(params.value(QStringLiteral("duration")).toInt()));
    if (!params.contains(QStringLiteral("aspectRatio")))
        params.insert(QStringLiteral("aspectRatio"), m_project->meta().value(QStringLiteral("aspectRatio")).toString(QStringLiteral("16:9")));
    // Frames go to the provider as absolute paths, and only if they are inside the project.
    params.remove(QStringLiteral("firstFrame"));
    params.remove(QStringLiteral("lastFrame"));
    if (const QString f = m_project->containedAbs(b.firstFrame); !f.isEmpty())
        params.insert(QStringLiteral("firstFrame"), f);
    if (const QString f = m_project->containedAbs(b.lastFrame); !f.isEmpty())
        params.insert(QStringLiteral("lastFrame"), f);
    const QString cutTitle = SceneCuts::find(whole, cut).value(QStringLiteral("title")).toString();
    return submit(key, cap,
                  cutTitle.isEmpty() ? tr("Take: %1").arg(s.value(QStringLiteral("title")).toString())
                                     : tr("Take: %1 · %2").arg(s.value(QStringLiteral("title")).toString(), cutTitle),
                  b, params, {{QStringLiteral("type"), QStringLiteral("take")}, {QStringLiteral("scene"), scene}, {QStringLiteral("cut"), cut}});
}

void Director::selectTake(const QString &scene, const QString &take) { chooseTake(scene, take); }

void Director::chooseTake(const QString &scene, const QString &take, bool show)
{
    auto s = m_project->scene(scene);
    const auto t = m_project->take(scene, take);
    if (s.isEmpty() || t.isEmpty())
        return;
    const QString cut = SceneCuts::of(s, t);
    s = SceneCuts::materialize(s);
    if (show)
        s.insert(QStringLiteral("currentCut"), cut);
    const QString before = SceneCuts::find(s, cut).value(QStringLiteral("selectedTake")).toString();
    s = SceneCuts::choose(s, cut, take);
    // In a hand-edited sequence, the cut's clips switch to the new take.
    QJsonArray clips = s.value(QStringLiteral("clips")).toArray();
    if (!clips.isEmpty() && before != take) {
        QList<int> mine;
        for (int i = 0; i < clips.size(); ++i)
            if (SceneCuts::of(s, m_project->take(scene, clips[i].toObject().value(QStringLiteral("take")).toString())) == cut)
                mine << i;
        if (!mine.isEmpty()) {
            QJsonObject c = Cut::makeClip(take, t.value(QStringLiteral("in")).toDouble(0), t.value(QStringLiteral("out")).toDouble(-1));
            c.insert(QStringLiteral("id"), clips[mine.first()].toObject().value(QStringLiteral("id")));
            clips[mine.first()] = c;
            for (int k = int(mine.size()) - 1; k > 0; --k)
                clips.removeAt(mine[k]);
            s.insert(QStringLiteral("clips"), clips);
        }
    }
    m_project->saveScene(s);
}

QVariantList Director::sceneCuts(const QString &scene) const
{
    const auto s = m_project->scene(scene);
    if (s.isEmpty())
        return {};
    QHash<QString, int> counts;
    for (const auto &tv : s.value(QStringLiteral("takes")).toArray())
        ++counts[SceneCuts::of(s, tv.toObject())];
    QVariantList out;
    const QString current = SceneCuts::current(s);
    for (const auto &cv : SceneCuts::list(s)) {
        QVariantMap m = cv.toObject().toVariantMap();
        m.insert(QStringLiteral("takeCount"), counts.value(m.value(QStringLiteral("id")).toString()));
        m.insert(QStringLiteral("current"), m.value(QStringLiteral("id")).toString() == current);
        const auto t = m_project->take(scene, m.value(QStringLiteral("selectedTake")).toString());
        m.insert(QStringLiteral("video"), t.value(QStringLiteral("video")).toString());
        m.insert(QStringLiteral("duration"), t.isEmpty() ? 0.0 : takeDuration(scene, t.value(QStringLiteral("id")).toString()));
        out << m;
    }
    return out;
}

QString Director::addCut(const QString &scene, const QString &afterCut)
{
    auto s = m_project->scene(scene);
    if (s.isEmpty())
        return {};
    s = SceneCuts::materialize(s);
    QJsonArray cuts = s.value(QStringLiteral("cuts")).toArray();
    const QString id = SceneCuts::newId(cuts);
    const int after = SceneCuts::indexOf(cuts, afterCut.isEmpty() ? SceneCuts::current(s) : afterCut);
    cuts.insert(after < 0 ? cuts.size() : after + 1,
                QJsonObject{{QStringLiteral("id"), id}, {QStringLiteral("title"), QString()}, {QStringLiteral("description"), QString()},
                            {QStringLiteral("params"), QJsonObject()}, {QStringLiteral("selectedTake"), QString()}});
    s.insert(QStringLiteral("cuts"), cuts);
    s.insert(QStringLiteral("currentCut"), id);
    s.insert(QStringLiteral("selectedTake"), QString());
    m_project->setStepLabel(tr("Add cut"));
    m_project->saveScene(s);
    return id;
}

QString Director::takeToCut(const QString &scene, const QString &take)
{
    auto s = SceneCuts::materialize(m_project->scene(scene));
    auto t = m_project->take(scene, take);
    if (s.isEmpty() || t.isEmpty())
        return {};
    const QString from = SceneCuts::of(s, t);
    const QJsonObject fromCut = SceneCuts::find(s, from);
    // The cut's other takes, newest last.
    QStringList others;
    for (const auto &v : s.value(QStringLiteral("takes")).toArray()) {
        const auto o = v.toObject();
        if (o.value(QStringLiteral("id")).toString() != take && SceneCuts::of(s, o) == from)
            others << o.value(QStringLiteral("id")).toString();
    }
    if (others.isEmpty()) {
        setError(tr("%1 is the only take of its cut, so it already plays as its own cut.").arg(take));
        return {};
    }

    QJsonArray cuts = s.value(QStringLiteral("cuts")).toArray();
    const int at = SceneCuts::indexOf(cuts, from);
    const QString id = SceneCuts::newId(cuts);
    const QString base = fromCut.value(QStringLiteral("title")).toString();
    QJsonObject params;
    if (const auto d = fromCut.value(QStringLiteral("params")).toObject().value(QStringLiteral("duration")); !d.isUndefined())
        params.insert(QStringLiteral("duration"), d);
    cuts.insert(at + 1, QJsonObject{{QStringLiteral("id"), id},
                                    {QStringLiteral("title"), base.isEmpty() ? QString() : tr("%1 (%2)").arg(base, take)},
                                    {QStringLiteral("description"), fromCut.value(QStringLiteral("description"))},
                                    {QStringLiteral("params"), params},
                                    {QStringLiteral("selectedTake"), take}});
    s.insert(QStringLiteral("cuts"), cuts);
    // The old cut keeps its pick, or takes its newest remaining take if this one was it.
    if (fromCut.value(QStringLiteral("selectedTake")).toString() == take)
        s = SceneCuts::choose(s, from, others.last());
    const QString fromPick = SceneCuts::find(s, from).value(QStringLiteral("selectedTake")).toString();

    // A hand-edited sequence: the take's clips now belong to the new cut; make sure both cuts play.
    QJsonArray clips = s.value(QStringLiteral("clips")).toArray();
    if (!clips.isEmpty()) {
        int lastOfFrom = -1, firstOfTake = -1;
        bool fromHasClip = false;
        for (int i = 0; i < clips.size(); ++i) {
            const QString ct = clips[i].toObject().value(QStringLiteral("take")).toString();
            if (ct == take) {
                if (firstOfTake < 0)
                    firstOfTake = i;
            } else if (SceneCuts::of(s, m_project->take(scene, ct)) == from) {
                lastOfFrom = i;
                fromHasClip = true;
            }
        }
        const auto clipOf = [&](const QString &tk) {
            const auto o = m_project->take(scene, tk);
            return Cut::makeClip(tk, o.value(QStringLiteral("in")).toDouble(0), o.value(QStringLiteral("out")).toDouble(-1));
        };
        if (firstOfTake < 0) {
            clips.insert(lastOfFrom < 0 ? clips.size() : lastOfFrom + 1, clipOf(take));
        } else if (!fromHasClip && !fromPick.isEmpty()) {
            clips.insert(firstOfTake, clipOf(fromPick));
        }
        s.insert(QStringLiteral("clips"), clips);
    }
    s.insert(QStringLiteral("currentCut"), id);
    s.insert(QStringLiteral("selectedTake"), take);

    m_project->endStep();
    m_project->setStepLabel(tr("Make %1 its own cut").arg(take));
    m_project->saveScene(s);
    t.insert(QStringLiteral("cut"), id);
    m_project->saveTake(scene, t);
    m_project->endStep();
    return id;
}

void Director::updateCut(const QString &scene, const QString &cut, const QVariantMap &fields)
{
    const auto s = m_project->scene(scene);
    QJsonObject c = SceneCuts::find(s, cut);
    if (c.isEmpty())
        return;
    merge(c, fields, {QStringLiteral("title"), QStringLiteral("description"), QStringLiteral("params")});
    m_project->saveScene(SceneCuts::replace(s, cut, c));
}

void Director::removeCut(const QString &scene, const QString &cut)
{
    auto s = m_project->scene(scene);
    QJsonArray cuts = SceneCuts::list(s);
    const int i = SceneCuts::indexOf(cuts, cut);
    if (i < 0 || cuts.size() < 2)
        return; // a scene keeps at least one cut
    m_project->setStepLabel(tr("Delete cut"));
    // Its takes go too (to the trash, so undo brings them back).
    for (const auto &tv : s.value(QStringLiteral("takes")).toArray())
        if (SceneCuts::of(s, tv.toObject()) == cut)
            m_project->removeTake(scene, tv.toObject().value(QStringLiteral("id")).toString());
    s = SceneCuts::materialize(m_project->scene(scene));
    cuts = s.value(QStringLiteral("cuts")).toArray();
    cuts.removeAt(SceneCuts::indexOf(cuts, cut));
    s.insert(QStringLiteral("cuts"), cuts);
    if (s.value(QStringLiteral("currentCut")).toString() == cut) {
        const auto next = cuts[std::min<int>(i, int(cuts.size()) - 1)].toObject();
        s.insert(QStringLiteral("currentCut"), next.value(QStringLiteral("id")));
        s.insert(QStringLiteral("selectedTake"), next.value(QStringLiteral("selectedTake")));
    }
    m_project->saveScene(s);
}

void Director::moveCut(const QString &scene, const QString &cut, int index)
{
    auto s = SceneCuts::materialize(m_project->scene(scene));
    QJsonArray cuts = s.value(QStringLiteral("cuts")).toArray();
    const int i = SceneCuts::indexOf(cuts, cut);
    if (i < 0 || i == index)
        return;
    const QJsonValue c = cuts.takeAt(i);
    cuts.insert(std::clamp(index, 0, int(cuts.size())), c);
    s.insert(QStringLiteral("cuts"), cuts);
    m_project->setStepLabel(tr("Move cut"));
    m_project->saveScene(s);
}

void Director::selectCut(const QString &scene, const QString &cut)
{
    auto s = m_project->scene(scene);
    const QJsonObject c = SceneCuts::find(s, cut);
    if (c.isEmpty() || (SceneCuts::current(s) == cut && s.contains(QStringLiteral("cuts"))))
        return;
    s = SceneCuts::materialize(s);
    s.insert(QStringLiteral("currentCut"), cut);
    s.insert(QStringLiteral("selectedTake"), c.value(QStringLiteral("selectedTake")));
    m_project->saveScene(s);
}

void Director::removeTake(const QString &scene, const QString &take) { m_project->removeTake(scene, take); }

void Director::importTake(const QString &scene, const QString &fileUrl)
{
    const QString path = pathFromUrl(fileUrl);
    const QString tmp = QDir(m_project->abs(QStringLiteral(".director/import"))).filePath(QFileInfo(path).fileName());
    QDir().mkpath(QFileInfo(tmp).absolutePath());
    QFile::remove(tmp);
    if (!QFile::copy(path, tmp)) {
        setError(tr("Could not import %1").arg(path));
        return;
    }
    const ProbeInfo info = m_media->probe(tmp);
    m_project->addTake(scene, tmp, {{QStringLiteral("imported"), QFileInfo(path).fileName()},
                                    {QStringLiteral("duration"), info.duration},
                                    {QStringLiteral("width"), info.width},
                                    {QStringLiteral("height"), info.height},
                                    {QStringLiteral("in"), 0.0},
                                    {QStringLiteral("out"), -1.0}});
}

void Director::updateTake(const QString &scene, const QString &take, const QVariantMap &fields)
{
    auto t = m_project->take(scene, take);
    if (t.isEmpty())
        return;
    merge(t, fields, {QStringLiteral("in"), QStringLiteral("out"), QStringLiteral("notes"), QStringLiteral("rating")});
    m_project->saveTake(scene, t);
}

void Director::trimTake(const QString &scene, const QString &take, double in, double out)
{
    auto t = m_project->take(scene, take);
    if (t.isEmpty())
        return;
    const double dur = takeDuration(scene, take);
    // Reuse the clip trim rules (minimum length, clamped to the video).
    const QJsonObject probe = Cut::makeClip(take, 0, -1);
    const QJsonObject trimmed = Cut::trim(QJsonArray{probe}, probe.value(QStringLiteral("id")).toString(), in, out, dur)[0].toObject();
    in = trimmed.value(QStringLiteral("in")).toDouble();
    out = trimmed.value(QStringLiteral("out")).toDouble(-1);
    if (dur > 0 && out >= dur - 0.01)
        out = -1; // to the end
    const double oldIn = t.value(QStringLiteral("in")).toDouble(0);
    const double oldOut = t.value(QStringLiteral("out")).toDouble(-1);
    if (std::abs(oldIn - in) < 0.001 && std::abs(oldOut - out) < 0.001)
        return;

    m_project->endStep();
    m_project->setStepLabel(in < 0.001 && out < 0 ? tr("Clear trim") : tr("Trim take"));
    t.insert(QStringLiteral("in"), in);
    t.insert(QStringLiteral("out"), out);
    m_project->saveTake(scene, t);

    // A hand-made sequence keeps its own clip trims; clips still using the take's old trim follow.
    auto s = m_project->scene(scene);
    QJsonArray clips = s.value(QStringLiteral("clips")).toArray();
    bool changed = false;
    const auto same = [](double a, double b) { return (a < 0 && b < 0) || std::abs(a - b) < 0.001; };
    for (int i = 0; i < clips.size(); ++i) {
        auto c = clips[i].toObject();
        if (c.value(QStringLiteral("take")).toString() != take)
            continue;
        const double cOut = c.value(QStringLiteral("out")).toDouble(-1);
        const bool oldWasEnd = oldOut < 0 || (dur > 0 && oldOut >= dur - 0.01);
        if (!same(c.value(QStringLiteral("in")).toDouble(), oldIn)
            || !(same(cOut, oldOut) || (oldWasEnd && (cOut < 0 || (dur > 0 && cOut >= dur - 0.01)))))
            continue;
        c.insert(QStringLiteral("in"), in);
        c.insert(QStringLiteral("out"), out);
        clips[i] = c;
        changed = true;
    }
    if (changed) {
        s.insert(QStringLiteral("clips"), clips);
        m_project->saveScene(s);
    }
    m_project->endStep();
}

QString Director::generateVoiceLine(const QString &scene, int dialogueIndex, const QString &modelKey)
{
    const auto s = m_project->scene(scene);
    const auto line = s.value(QStringLiteral("dialogue")).toArray().at(dialogueIndex).toObject();
    const QString text = line.value(QStringLiteral("line")).toString().trimmed();
    if (text.isEmpty())
        return {};
    const auto ch = m_project->character(line.value(QStringLiteral("character")).toString());
    const auto voice = ch.value(QStringLiteral("voice")).toObject();
    const QString key = resolveModel(Cap::Voice, modelKey.isEmpty() ? voice.value(QStringLiteral("model")).toString() : modelKey);
    PromptBundle b;
    b.text = text;
    return submit(key, Cap::Voice, tr("Voice: %1 – \"%2\"").arg(ch.value(kName).toString(), text.left(40)), b,
                  {{QStringLiteral("text"), text}, {QStringLiteral("voiceId"), voice.value(QStringLiteral("id")).toString()}},
                  {{QStringLiteral("type"), QStringLiteral("voice")}, {QStringLiteral("scene"), scene}, {QStringLiteral("index"), dialogueIndex}});
}

// ===================================================================== graybox

QString Director::createEdit(const QString &scene, const QString &take)
{
    // Edits apply to the original take; stitched takes are just choices between them.
    return m_project->addEdit(scene, baseTake(scene, take));
}

void Director::updateEdit(const QString &scene, const QString &edit, const QVariantMap &fields)
{
    auto e = m_project->edit(scene, edit);
    if (e.isEmpty())
        return;
    merge(e, fields, {QStringLiteral("instruction"), QStringLiteral("tracks"), QStringLiteral("model"),
                      QStringLiteral("sectionIn"), QStringLiteral("sectionOut")});
    m_project->saveEdit(scene, e);
}

void Director::removeEdit(const QString &scene, const QString &edit) { m_project->removeEdit(scene, edit); }

QVariantList Director::grayboxBoxesAt(const QVariantList &tracks, double t) const
{
    return Graybox::boxesAt(Graybox::tracksFromJson(QJsonArray::fromVariantList(tracks)), t).toVariantList();
}

QVariantList Director::grayboxSetKey(const QVariantList &tracks, const QString &trackId, double t,
                                     double x, double y, double w, double h) const
{
    auto list = Graybox::tracksFromJson(QJsonArray::fromVariantList(tracks));
    for (auto &tr : list)
        if (tr.id == trackId)
            Graybox::setKey(tr, t, QRectF(x, y, w, h));
    return Graybox::tracksToJson(list).toVariantList();
}

QVariantList Director::grayboxRemoveKey(const QVariantList &tracks, const QString &trackId, double t) const
{
    auto list = Graybox::tracksFromJson(QJsonArray::fromVariantList(tracks));
    for (auto &tr : list) {
        if (tr.id != trackId || tr.keys.size() <= 1)
            continue;
        tr.keys.removeIf([t](const GrayKeyframe &k) { return std::abs(k.t - t) < 0.05; });
    }
    return Graybox::tracksToJson(list).toVariantList();
}

QVariantList Director::grayboxAddTrack(const QVariantList &tracks, const QString &mode, double t,
                                       const QString &shape) const
{
    auto list = Graybox::tracksFromJson(QJsonArray::fromVariantList(tracks));
    GrayTrack tr;
    tr.id = QUuid::createUuid().toString(QUuid::WithoutBraces).left(8);
    tr.mode = mode == QLatin1String("reveal") ? QStringLiteral("reveal") : QStringLiteral("cover");
    tr.shape = (shape == QLatin1String("ellipse") || shape == QLatin1String("brush")) ? shape : QStringLiteral("rect");
    // Brush tracks start as the whole frame so strokes are painted in frame coordinates; move
    // and scale the box afterwards to track the painted shape.
    tr.keys.append({t, tr.shape == QLatin1String("brush") ? QRectF(0, 0, 1, 1) : QRectF(0.35, 0.3, 0.3, 0.4)});
    list << tr;
    return Graybox::tracksToJson(list).toVariantList();
}

QVariantList Director::grayboxAddStroke(const QVariantList &tracks, const QString &trackId, double t,
                                        const QVariantList &points, double radius) const
{
    auto list = Graybox::tracksFromJson(QJsonArray::fromVariantList(tracks));
    for (auto &tr : list) {
        if (tr.id != trackId)
            continue;
        const QRectF box = tr.boxAt(t);
        if (box.width() <= 0 || box.height() <= 0)
            break;
        GrayStroke st;
        st.radius = radius / box.width(); // stored relative to the box
        for (int i = 0; i + 1 < points.size(); i += 2)
            st.points.append(QPointF((points[i].toDouble() - box.x()) / box.width(),
                                     (points[i + 1].toDouble() - box.y()) / box.height()));
        if (!st.points.isEmpty()) {
            tr.shape = QStringLiteral("brush");
            tr.strokes.append(st);
        }
    }
    return Graybox::tracksToJson(list).toVariantList();
}

QVariantList Director::grayboxClearStrokes(const QVariantList &tracks, const QString &trackId) const
{
    auto list = Graybox::tracksFromJson(QJsonArray::fromVariantList(tracks));
    for (auto &tr : list)
        if (tr.id == trackId)
            tr.strokes.clear();
    return Graybox::tracksToJson(list).toVariantList();
}

QVariantMap Director::composeEdit(const QString &scene, const QString &edit, const QString &modelKey)
{
    const auto e = m_project->edit(scene, edit);
    const QString key = resolveModel(Cap::VideoEdit, modelKey.isEmpty() ? e.value(QStringLiteral("model")).toString() : modelKey);
    PromptComposer composer(*m_project, *m_templates);
    return bundleToVariant(composer.composeGrayboxEdit(m_project->scene(scene), e, e.value(QStringLiteral("rendered")).toString(), limitsFor(key)), key);
}

void Director::renderEdit(const QString &scene, const QString &edit, bool submitAfter, const QString &modelKey,
                          const QString &promptOverride)
{
    const auto e = m_project->edit(scene, edit);
    const QString busyKey = scene + QLatin1Char('/') + edit;
    if (e.isEmpty() || m_busyEdits.contains(busyKey))
        return;
    const auto take = m_project->take(scene, e.value(QStringLiteral("take")).toString());
    const QString src = m_project->abs(take.value(QStringLiteral("video")).toString());
    const auto tracks = Graybox::tracksFromJson(e.value(QStringLiteral("tracks")).toArray());
    if (!QFileInfo::exists(src)) {
        setError(tr("The take's video file is missing."));
        return;
    }
    if (tracks.isEmpty()) {
        setError(tr("Add at least one graybox first."));
        return;
    }
    // An optional section [sectionIn, sectionOut] of the take: only that part is edited.
    const double takeDur = m_media->probe(src).duration;
    double secIn = std::max(0.0, e.value(QStringLiteral("sectionIn")).toDouble(0));
    double secOut = e.value(QStringLiteral("sectionOut")).toDouble(-1);
    if (secOut <= secIn || secOut >= takeDur - 0.02)
        secOut = -1;
    if (secIn < 0.02)
        secIn = 0;
    const bool section = secIn > 0 || secOut > 0;
    const QString rel = QStringLiteral("scenes/%1/edits/%2.masked.mp4").arg(scene, edit);
    m_project->removeContained(rel);
    m_busyEdits.insert(busyKey, 0.0);
    emit busyEditsChanged();
    MediaTask *t = m_media->renderGraybox(src, tracks, m_project->abs(rel), secIn, secOut);
    connect(t, &MediaTask::progressChanged, this, [this, busyKey](double p) {
        m_busyEdits.insert(busyKey, p);
        emit busyEditsChanged();
    });
    const QString root = m_project->root();
    const double editLength = (secOut > 0 ? secOut : takeDur) - secIn;
    connect(t, &MediaTask::finished, this, [this, t, scene, edit, rel, submitAfter, modelKey, promptOverride, busyKey, root,
                                             section, secIn, secOut, editLength](bool ok, const QString &err) {
        t->deleteLater();
        m_busyEdits.remove(busyKey);
        emit busyEditsChanged();
        if (m_project->root() != root)
            return; // the project was closed or switched while rendering
        if (!ok) {
            setError(tr("Graybox render failed: %1").arg(err));
            return;
        }
        auto e = m_project->edit(scene, edit);
        e.insert(QStringLiteral("rendered"), rel);
        e.insert(QStringLiteral("renderedSection"), section ? QJsonObject{{QStringLiteral("in"), secIn}, {QStringLiteral("out"), secOut}}
                                                            : QJsonValue());
        m_project->saveEdit(scene, e);
        if (!submitAfter) {
            emit toast(tr("Graybox video rendered."), QStringLiteral("success"));
            return;
        }
        const QString key = resolveModel(Cap::VideoEdit, modelKey.isEmpty() ? e.value(QStringLiteral("model")).toString() : modelKey);
        PromptComposer composer(*m_project, *m_templates);
        PromptBundle b = composer.composeGrayboxEdit(m_project->scene(scene), e, rel, limitsFor(key));
        if (!promptOverride.trimmed().isEmpty())
            b.text = promptOverride;
        submit(key, Cap::VideoEdit, tr("Graybox edit: %1").arg(m_project->scene(scene).value(QStringLiteral("title")).toString()), b,
               // Edit models keep the input's length; video models asked to edit need one.
               {{QStringLiteral("aspectRatio"), m_project->meta().value(QStringLiteral("aspectRatio")).toString(QStringLiteral("16:9"))},
                {QStringLiteral("duration"), m_registry->model(key).fitDuration(int(std::ceil(editLength - 0.01)))}},
               // Whole-take edits are a section covering the whole take: the result is held on the
               // edit for review either way, and approving it makes the new take.
               {{QStringLiteral("type"), QStringLiteral("editSection")}, {QStringLiteral("scene"), scene},
                {QStringLiteral("parentTake"), e.value(QStringLiteral("take"))}, {QStringLiteral("edit"), edit},
                {QStringLiteral("sectionIn"), secIn}, {QStringLiteral("sectionOut"), secOut}});
    });
}

namespace {
// A result that replaces the whole take rather than a section of it.
bool isWholeTake(const QJsonObject &result)
{
    return result.value(QStringLiteral("in")).toDouble() < 0.01 && result.value(QStringLiteral("out")).toDouble(-1) < 0;
}

// [in, out] of a section edit's result, with out < 0 resolved to `length`.
QPair<double, double> sectionRange(const QJsonObject &result, double length)
{
    const double in = result.value(QStringLiteral("in")).toDouble();
    double out = result.value(QStringLiteral("out")).toDouble(-1);
    if (out <= in)
        out = length;
    return {in, out};
}
} // namespace

QString Director::baseTake(const QString &scene, const QString &take) const
{
    const QString base = m_project->take(scene, take).value(QStringLiteral("base")).toString();
    return base.isEmpty() ? take : base;
}

QVariantList Director::takeSections(const QString &scene, const QString &take) const
{
    const QString base = baseTake(scene, take);
    const double baseLen = takeDuration(scene, base);
    QStringList chosen;
    for (const auto &v : m_project->take(scene, take).value(QStringLiteral("sections")).toArray())
        chosen << v.toObject().value(QStringLiteral("edit")).toString();

    // Approved section edits of the base take, grouped where they overlap.
    struct Option { QString edit; double in, out, length; QString label; };
    QList<Option> opts;
    for (const auto &ev : m_project->scene(scene).value(QStringLiteral("edits")).toArray()) {
        const auto e = m_project->edit(scene, ev.toObject().value(QStringLiteral("id")).toString());
        const auto result = e.value(QStringLiteral("result")).toObject();
        if (e.value(QStringLiteral("take")).toString() != base || !e.value(QStringLiteral("approved")).toBool() || result.isEmpty()
            || isWholeTake(result)) // whole-take edits are takes of their own
            continue;
        const auto [in, out] = sectionRange(result, baseLen);
        QString instruction = e.value(QStringLiteral("instruction")).toString().simplified();
        if (instruction.size() > 32)
            instruction = instruction.left(31) + QChar(0x2026);
        // A longer result is trimmed to its section when stitched (see stitchSections).
        opts << Option{e.value(QStringLiteral("id")).toString(), in, out, std::min(result.value(QStringLiteral("length")).toDouble(out - in), out - in),
                       instruction.isEmpty() ? e.value(QStringLiteral("id")).toString() : QStringLiteral("%1 · %2").arg(e.value(QStringLiteral("id")).toString(), instruction)};
    }
    std::sort(opts.begin(), opts.end(), [](const Option &x, const Option &y) { return x.in < y.in; });
    QList<QList<Option>> groups;
    double groupEnd = -1;
    for (const auto &o : opts) {
        if (groups.isEmpty() || o.in >= groupEnd - 0.01) {
            groups.append({o});
            groupEnd = o.out;
        } else {
            groups.last().append(o);
            groupEnd = std::max(groupEnd, o.out);
        }
    }

    // Positions in this take's own time: chosen replacements may be longer or shorter than
    // what they replace, which shifts everything after them.
    QVariantList out;
    double shift = 0;
    for (const auto &g : groups) {
        double in = g.first().in, end = g.first().out;
        for (const auto &o : g) {
            in = std::min(in, o.in);
            end = std::max(end, o.out);
        }
        QString pick;
        double grow = 0;
        QVariantList options{QVariantMap{{QStringLiteral("edit"), QString()}, {QStringLiteral("label"), tr("Original (%1)").arg(base)}}};
        for (const auto &o : g) {
            options << QVariantMap{{QStringLiteral("edit"), o.edit}, {QStringLiteral("label"), o.label}};
            if (chosen.contains(o.edit)) {
                pick = o.edit;
                grow = o.length - (o.out - o.in);
            }
        }
        out << QVariantMap{{QStringLiteral("in"), in},
                           {QStringLiteral("out"), end},
                           {QStringLiteral("start"), in + shift},
                           {QStringLiteral("end"), end + shift + grow},
                           {QStringLiteral("options"), options},
                           {QStringLiteral("chosen"), pick}};
        shift += grow;
    }
    return out;
}

void Director::chooseSection(const QString &scene, const QString &take, double sectionIn, const QString &edit)
{
    const QString base = baseTake(scene, take);
    // The group at sectionIn (in base time) loses its current pick; `edit` (if any) takes over.
    QVariantMap group;
    for (const auto &g : takeSections(scene, take))
        if (std::abs(g.toMap().value(QStringLiteral("in")).toDouble() - sectionIn) < 0.01)
            group = g.toMap();
    if (group.isEmpty())
        return;
    QStringList inGroup;
    for (const auto &o : group.value(QStringLiteral("options")).toList())
        inGroup << o.toMap().value(QStringLiteral("edit")).toString();
    QStringList picks;
    for (const auto &v : m_project->take(scene, take).value(QStringLiteral("sections")).toArray())
        if (!inGroup.contains(v.toObject().value(QStringLiteral("edit")).toString()))
            picks << v.toObject().value(QStringLiteral("edit")).toString();
    if (!edit.isEmpty())
        picks << edit;
    showCombination(scene, base, picks);
}

void Director::showCombination(const QString &scene, const QString &base, QStringList picks)
{
    picks.removeAll(QString());
    picks.sort();
    const auto select = [this, scene](const QString &id) {
        if (m_project->scene(scene).value(QStringLiteral("selectedTake")).toString() != id)
            chooseTake(scene, id);
    };
    if (picks.isEmpty()) {
        select(base);
        return;
    }
    // Reuse a take already stitched from the same choices.
    for (const auto &tv : m_project->scene(scene).value(QStringLiteral("takes")).toArray()) {
        const auto t = tv.toObject();
        if (t.value(QStringLiteral("base")).toString() != base)
            continue;
        QStringList have;
        for (const auto &v : t.value(QStringLiteral("sections")).toArray())
            have << v.toObject().value(QStringLiteral("edit")).toString();
        have.sort();
        if (have == picks) {
            select(t.value(QStringLiteral("id")).toString());
            return;
        }
    }

    const QString busyKey = scene + QLatin1Char('/') + base;
    if (m_busyEdits.contains(busyKey))
        return;
    const QString original = m_project->abs(m_project->take(scene, base).value(QStringLiteral("video")).toString());
    const double baseLen = takeDuration(scene, base);
    QList<MediaService::Replacement> parts;
    QJsonArray sections;
    QJsonObject sidecar;
    for (const QString &id : picks) {
        const auto e = m_project->edit(scene, id);
        const auto result = e.value(QStringLiteral("result")).toObject();
        const QString seg = m_project->abs(result.value(QStringLiteral("video")).toString());
        if (result.isEmpty() || !QFileInfo::exists(seg)) {
            setError(tr("The edited section of %1 is missing.").arg(id));
            return;
        }
        const auto [in, out] = sectionRange(result, baseLen);
        parts << MediaService::Replacement{in, out, seg};
        sections.append(QJsonObject{{QStringLiteral("edit"), id}, {QStringLiteral("in"), in}, {QStringLiteral("out"), out}});
        sidecar = result.value(QStringLiteral("sidecar")).toObject(); // provenance of the latest edit
    }
    if (!QFileInfo::exists(original)) {
        setError(tr("The take's video file is missing."));
        return;
    }
    const QString dst = m_project->abs(QStringLiteral("scenes/%1/edits/%2-%3.stitched.mp4").arg(scene, base, picks.join(QLatin1Char('+'))));
    m_busyEdits.insert(busyKey, 0.0);
    emit busyEditsChanged();
    MediaTask *t = m_media->stitchSections(original, parts, dst);
    connect(t, &MediaTask::progressChanged, this, [this, busyKey](double p) {
        m_busyEdits.insert(busyKey, p);
        emit busyEditsChanged();
    });
    const QString root = m_project->root();
    connect(t, &MediaTask::finished, this, [this, t, scene, base, picks, sections, sidecar, dst, busyKey, root](bool ok, const QString &err) mutable {
        t->deleteLater();
        m_busyEdits.remove(busyKey);
        emit busyEditsChanged();
        if (m_project->root() != root)
            return;
        if (!ok) {
            setError(tr("Stitching the edit failed: %1").arg(err));
            return;
        }
        const ProbeInfo info = m_media->probe(dst);
        sidecar.insert(QStringLiteral("base"), base);
        sidecar.insert(QStringLiteral("parentTake"), base);
        sidecar.insert(QStringLiteral("edit"), picks.last());
        sidecar.insert(QStringLiteral("sections"), sections);
        sidecar.insert(QStringLiteral("cut"), SceneCuts::of(m_project->scene(scene), m_project->take(scene, base)));
        sidecar.insert(QStringLiteral("duration"), info.duration);
        sidecar.insert(QStringLiteral("width"), info.width);
        sidecar.insert(QStringLiteral("height"), info.height);
        sidecar.insert(QStringLiteral("in"), 0.0);
        sidecar.insert(QStringLiteral("out"), -1.0);
        m_project->setStepLabel(tr("Choose edited sections"));
        const QString id = m_project->addTake(scene, dst, sidecar);
        if (!id.isEmpty())
            chooseTake(scene, id);
    });
}

void Director::approveEdit(const QString &scene, const QString &edit)
{
    auto e = m_project->edit(scene, edit);
    if (e.isEmpty() || e.value(QStringLiteral("result")).toObject().isEmpty())
        return;
    const QString base = e.value(QStringLiteral("take")).toString();
    e.insert(QStringLiteral("approved"), true);
    m_project->setStepLabel(tr("Approve edit"));
    m_project->saveEdit(scene, e);
    const auto result = e.value(QStringLiteral("result")).toObject();
    if (isWholeTake(result)) {
        // A whole-take edit is a new take of its own, linked to the take it edits.
        const QString src = m_project->abs(result.value(QStringLiteral("video")).toString());
        const QString copy = src + QStringLiteral(".approved.mp4"); // addTake moves its input; the result stays for review
        QFile::remove(copy);
        if (!QFile::copy(src, copy)) {
            setError(tr("Could not copy the edited take."));
            return;
        }
        const ProbeInfo info = m_media->probe(copy);
        QJsonObject sidecar = result.value(QStringLiteral("sidecar")).toObject();
        sidecar.insert(QStringLiteral("parentTake"), base);
        sidecar.insert(QStringLiteral("edit"), edit);
        sidecar.insert(QStringLiteral("cut"), SceneCuts::of(m_project->scene(scene), m_project->take(scene, base)));
        sidecar.insert(QStringLiteral("duration"), info.duration);
        sidecar.insert(QStringLiteral("width"), info.width);
        sidecar.insert(QStringLiteral("height"), info.height);
        sidecar.insert(QStringLiteral("in"), 0.0);
        sidecar.insert(QStringLiteral("out"), -1.0);
        const QString id = m_project->addTake(scene, copy, sidecar);
        QFile::remove(copy);
        if (id.isEmpty())
            return;
        chooseTake(scene, id);
        emit toast(tr("Edit approved as %1.").arg(id), QStringLiteral("success"));
        return;
    }
    // Show it in place of its section, keeping the choices already made for other sections.
    const QString current = m_project->scene(scene).value(QStringLiteral("selectedTake")).toString();
    const QString from = baseTake(scene, current) == base ? current : base;
    const double sectionIn = e.value(QStringLiteral("result")).toObject().value(QStringLiteral("in")).toDouble();
    for (const auto &g : takeSections(scene, from)) {
        const auto m = g.toMap();
        if (sectionIn >= m.value(QStringLiteral("in")).toDouble() - 0.01 && sectionIn < m.value(QStringLiteral("out")).toDouble()) {
            chooseSection(scene, from, m.value(QStringLiteral("in")).toDouble(), edit);
            break;
        }
    }
    emit toast(tr("Edit approved. Pick between it and the original from the dropdown under the scrubber."), QStringLiteral("success"));
}

void Director::discardEditResult(const QString &scene, const QString &edit)
{
    auto e = m_project->edit(scene, edit);
    const QString video = e.value(QStringLiteral("result")).toObject().value(QStringLiteral("video")).toString();
    if (video.isEmpty())
        return;
    e.remove(QStringLiteral("result"));
    e.remove(QStringLiteral("approved"));
    m_project->setStepLabel(tr("Discard edit result"));
    m_project->saveEdit(scene, e);
}

// ===================================================================== timeline

QVariantList Director::timeline() const
{
    QVariantList out;
    double start = 0;
    for (const auto &s : m_project->scenes()) {
        const QString slug = s.value(kSlug).toString();
        const double sceneStart = start;
        QVariantList clips;
        for (const auto &cv : Cut::effective(s, s.value(QStringLiteral("takes")).toArray())) {
            const auto c = cv.toObject();
            const auto take = m_project->take(slug, c.value(QStringLiteral("take")).toString());
            const QString video = take.value(QStringLiteral("video")).toString();
            if (video.isEmpty())
                continue;
            const double dur = takeDuration(slug, take.value(QStringLiteral("id")).toString());
            const double len = Cut::length(c, dur);
            const double in = c.value(QStringLiteral("in")).toDouble();
            clips << QVariantMap{{QStringLiteral("id"), c.value(QStringLiteral("id")).toString()},
                                 {QStringLiteral("take"), take.value(QStringLiteral("id")).toString()},
                                 {QStringLiteral("video"), video},
                                 {QStringLiteral("in"), in},
                                 {QStringLiteral("out"), in + len},
                                 {QStringLiteral("takeDuration"), dur},
                                 {QStringLiteral("start"), start},
                                 {QStringLiteral("length"), len}};
            start += len;
        }
        QVariantList voice;
        for (const auto &dv : s.value(QStringLiteral("dialogue")).toArray()) {
            const auto d = dv.toObject();
            if (!d.value(QStringLiteral("audio")).toString().isEmpty())
                voice << QVariantMap{{QStringLiteral("path"), d.value(QStringLiteral("audio")).toString()},
                                     {QStringLiteral("start"), sceneStart + d.value(QStringLiteral("offset")).toDouble()},
                                     {QStringLiteral("line"), d.value(QStringLiteral("line")).toString()}};
        }
        out << QVariantMap{{QStringLiteral("scene"), slug},
                           {QStringLiteral("title"), s.value(QStringLiteral("title")).toString()},
                           {QStringLiteral("implicit"), Cut::isImplicit(s)},
                           {QStringLiteral("clips"), clips},
                           {QStringLiteral("start"), sceneStart},
                           {QStringLiteral("length"), start - sceneStart},
                           {QStringLiteral("voice"), voice}};
    }
    return out;
}

void Director::exportTimeline(const QString &fileUrl)
{
    if (m_exportTask)
        return;
    QString dst = pathFromUrl(fileUrl);
    if (QFileInfo(dst).suffix().isEmpty())
        dst += QStringLiteral(".mp4");
    QJsonArray clips, voice;
    int tallest = 0; // export at the takes' resolution: 1080p if any take is
    for (const auto &v : timeline()) {
        const auto m = v.toMap();
        for (const auto &cv : m.value(QStringLiteral("clips")).toList()) {
            const auto c = cv.toMap();
            const auto t = m_project->take(m.value(QStringLiteral("scene")).toString(), c.value(QStringLiteral("take")).toString());
            tallest = std::max(tallest, std::min(t.value(QStringLiteral("width")).toInt(), t.value(QStringLiteral("height")).toInt()));
            clips.append(QJsonObject{{QStringLiteral("path"), m_project->abs(c.value(QStringLiteral("video")).toString())},
                                     {QStringLiteral("in"), c.value(QStringLiteral("in")).toDouble()},
                                     {QStringLiteral("out"), c.value(QStringLiteral("out")).toDouble()}});
        }
        for (const auto &vv : m.value(QStringLiteral("voice")).toList()) {
            const auto vm = vv.toMap();
            voice.append(QJsonObject{{QStringLiteral("path"), m_project->abs(vm.value(QStringLiteral("path")).toString())},
                                     {QStringLiteral("start"), vm.value(QStringLiteral("start")).toDouble()}});
        }
    }
    const QString ar = m_project->meta().value(QStringLiteral("aspectRatio")).toString(QStringLiteral("16:9"));
    const bool hd = tallest >= 1000;
    const QSize size = ar == QLatin1String("9:16") ? (hd ? QSize(1080, 1920) : QSize(720, 1280))
                     : ar == QLatin1String("1:1")  ? QSize(1080, 1080)
                                                   : (hd ? QSize(1920, 1080) : QSize(1280, 720));
    m_exportProgress = 0;
    m_exportTask = m_media->exportTimeline(clips, voice, dst, size.width(), size.height(), 24);
    emit exportChanged();
    connect(m_exportTask, &MediaTask::progressChanged, this, [this](double p) {
        m_exportProgress = p;
        emit exportChanged();
    });
    connect(m_exportTask, &MediaTask::finished, this, [this, dst](bool ok, const QString &err) {
        m_exportTask->deleteLater();
        m_exportTask = nullptr;
        emit exportChanged();
        if (ok)
            emit toast(tr("Exported %1").arg(QFileInfo(dst).fileName()), QStringLiteral("success"));
        else
            setError(tr("Export failed: %1").arg(err));
    });
}

void Director::exportClips(const QString &folderUrl)
{
    if (m_exportTask)
        return;
    const QString dir = pathFromUrl(folderUrl);
    if (dir.isEmpty() || !QDir().mkpath(dir)) {
        setError(tr("Cannot write to %1").arg(dir));
        return;
    }
    struct Item { QString src, dst; double in, out; };
    auto items = std::make_shared<QList<Item>>();
    int sceneNo = 0;
    for (const auto &v : timeline()) {
        const auto m = v.toMap();
        ++sceneNo;
        int clipNo = 0;
        for (const auto &cv : m.value(QStringLiteral("clips")).toList()) {
            const auto c = cv.toMap();
            const QString name = QStringLiteral("%1-%2-%3.mp4").arg(sceneNo, 2, 10, QLatin1Char('0'))
                                     .arg(m.value(QStringLiteral("scene")).toString()).arg(++clipNo);
            items->append({m_project->abs(c.value(QStringLiteral("video")).toString()), QDir(dir).filePath(name),
                           c.value(QStringLiteral("in")).toDouble(), c.value(QStringLiteral("out")).toDouble()});
        }
    }
    if (items->isEmpty()) {
        setError(tr("Nothing to export: no scene has a clip."));
        return;
    }
    const int total = int(items->size());
    auto index = std::make_shared<int>(0);
    auto next = std::make_shared<std::function<void()>>();
    *next = [this, items, index, total, next, dir] {
        if (*index >= total) {
            m_exportTask = nullptr;
            emit exportChanged();
            emit toast(tr("Exported %n clip(s) to %1", "", total).arg(dir), QStringLiteral("success"));
            *next = nullptr; // break the self-reference
            return;
        }
        const Item item = items->at(*index);
        m_exportTask = m_media->trim(item.src, item.in, item.out, item.dst);
        emit exportChanged();
        connect(m_exportTask, &MediaTask::progressChanged, this, [this, index, total](double p) {
            m_exportProgress = (*index + p) / total;
            emit exportChanged();
        });
        connect(m_exportTask, &MediaTask::finished, this, [this, index, next](bool ok, const QString &err) {
            m_exportTask->deleteLater();
            if (!ok) {
                m_exportTask = nullptr;
                emit exportChanged();
                setError(tr("Clip export failed: %1").arg(err));
                *next = nullptr;
                return;
            }
            ++*index;
            (*next)();
        });
    };
    m_exportProgress = 0;
    (*next)();
}

// ===================================================================== the cut

double Director::takeDuration(const QString &scene, const QString &take) const
{
    const auto t = m_project->take(scene, take);
    double d = t.value(QStringLiteral("duration")).toDouble();
    if (d <= 0 && !t.value(QStringLiteral("video")).toString().isEmpty())
        d = m_media->probe(m_project->abs(t.value(QStringLiteral("video")).toString())).duration;
    return d;
}

QJsonArray Director::materializedClips(const QString &scene) const
{
    const auto s = m_project->scene(scene);
    QJsonArray clips = Cut::effective(s, s.value(QStringLiteral("takes")).toArray());
    for (int i = 0; i < clips.size(); ++i) {
        auto c = clips[i].toObject();
        if (c.value(QStringLiteral("id")).toString() == QLatin1String("auto")) {
            c.insert(QStringLiteral("id"), Cut::newId());
            clips[i] = c;
        }
    }
    return clips;
}

void Director::saveClips(const QString &scene, const QJsonArray &clips, const QString &label)
{
    auto s = m_project->scene(scene);
    if (s.isEmpty())
        return;
    m_project->endStep(); // every cut edit is its own undo step
    m_project->setStepLabel(label);
    s.insert(QStringLiteral("clips"), clips);
    m_project->saveScene(s);
    m_project->endStep();
}

QVariantList Director::sceneClips(const QString &scene) const
{
    for (const auto &v : timeline())
        if (v.toMap().value(QStringLiteral("scene")).toString() == scene)
            return v.toMap().value(QStringLiteral("clips")).toList();
    return {};
}

QString Director::addClip(const QString &scene, const QString &take)
{
    if (m_project->take(scene, take).isEmpty())
        return {};
    const QJsonObject clip = Cut::makeClip(take);
    saveClips(scene, Cut::insertAfter(materializedClips(scene), QString(), clip), tr("Add clip"));
    return clip.value(QStringLiteral("id")).toString();
}

namespace {
QString idOrFirst(const QJsonArray &clips, const QString &clipId)
{
    // The implicit clip has the id "auto"; after materializing it has a new id.
    if (clipId == QLatin1String("auto") && clips.size() == 1)
        return clips[0].toObject().value(QStringLiteral("id")).toString();
    return clipId;
}
} // namespace

void Director::splitClip(const QString &scene, const QString &clipId, double sourceTime)
{
    const QJsonArray clips = materializedClips(scene);
    const QString id = idOrFirst(clips, clipId);
    const int i = Cut::indexOf(clips, id);
    if (i < 0)
        return;
    const double dur = takeDuration(scene, clips[i].toObject().value(QStringLiteral("take")).toString());
    const QJsonArray result = Cut::split(clips, id, sourceTime, dur);
    if (result.size() != clips.size())
        saveClips(scene, result, tr("Split clip"));
}

void Director::trimClip(const QString &scene, const QString &clipId, double in, double out)
{
    const QJsonArray clips = materializedClips(scene);
    const QString id = idOrFirst(clips, clipId);
    const int i = Cut::indexOf(clips, id);
    if (i < 0)
        return;
    const double dur = takeDuration(scene, clips[i].toObject().value(QStringLiteral("take")).toString());
    saveClips(scene, Cut::trim(clips, id, in, out, dur), tr("Trim clip"));
}

void Director::moveClip(const QString &scene, const QString &clipId, int index)
{
    const QJsonArray clips = materializedClips(scene);
    const QString id = idOrFirst(clips, clipId);
    if (Cut::indexOf(clips, id) == index)
        return;
    saveClips(scene, Cut::move(clips, id, index), tr("Move clip"));
}

void Director::removeClip(const QString &scene, const QString &clipId)
{
    const QJsonArray clips = materializedClips(scene);
    QJsonArray result = Cut::remove(clips, idOrFirst(clips, clipId));
    // An explicitly empty cut must stay explicit, or the selected take would come back.
    saveClips(scene, result, tr("Remove clip"));
    if (result.isEmpty()) {
        // Nothing left in the sequence: no cut has a chosen take any more.
        auto s = SceneCuts::materialize(m_project->scene(scene));
        for (const auto &cv : SceneCuts::list(s))
            s = SceneCuts::choose(s, cv.toObject().value(QStringLiteral("id")).toString(), QString());
        s.insert(QStringLiteral("clips"), QJsonArray());
        s.insert(QStringLiteral("selectedTake"), QString());
        m_project->saveScene(s);
    }
}

void Director::resetCut(const QString &scene)
{
    auto s = m_project->scene(scene);
    if (s.isEmpty())
        return;
    m_project->setStepLabel(tr("Reset cut"));
    s = SceneCuts::materialize(s);
    s.insert(QStringLiteral("clips"), QJsonArray());
    // Back to the chosen take of each cut; a cut without one gets its latest take.
    for (const auto &cv : SceneCuts::list(s)) {
        const auto c = cv.toObject();
        if (!c.value(QStringLiteral("selectedTake")).toString().isEmpty())
            continue;
        QString last;
        for (const auto &tv : s.value(QStringLiteral("takes")).toArray())
            if (SceneCuts::of(s, tv.toObject()) == c.value(QStringLiteral("id")).toString())
                last = tv.toObject().value(QStringLiteral("id")).toString();
        if (!last.isEmpty())
            s = SceneCuts::choose(s, c.value(QStringLiteral("id")).toString(), last);
    }
    m_project->saveScene(s);
}

// ===================================================================== continuity

QVariantMap Director::composeExtend(const QString &scene, const QString &take, const QString &instruction,
                                    const QString &modelKey)
{
    const QString key = resolveModel(Cap::VideoExtend, modelKey);
    PromptComposer composer(*m_project, *m_templates);
    const QString video = m_project->take(scene, take).value(QStringLiteral("video")).toString();
    return bundleToVariant(composer.composeExtend(m_project->scene(scene), video, instruction, limitsFor(key)), key);
}

QString Director::extendTake(const QString &scene, const QString &take, const QString &instruction, int duration,
                             const QString &modelKey, const QString &promptOverride)
{
    const auto t = m_project->take(scene, take);
    if (t.isEmpty() || t.value(QStringLiteral("video")).toString().isEmpty())
        return {};
    const QString key = resolveModel(Cap::VideoExtend, modelKey);
    const ModelInfo m = m_registry->model(key);
    if (!m.caps.isEmpty() && !m.has(Cap::VideoExtend)) {
        setError(tr("%1 cannot extend clips. Pick a model with “Extend” in Preferences → Default models.").arg(m.name.isEmpty() ? m.id : m.name));
        return {};
    }
    PromptComposer composer(*m_project, *m_templates);
    PromptBundle b = composer.composeExtend(m_project->scene(scene), t.value(QStringLiteral("video")).toString(), instruction, limitsFor(key));
    if (!promptOverride.trimmed().isEmpty())
        b.text = promptOverride;
    QJsonObject params{{QStringLiteral("duration"), m_registry->model(key).fitDuration(duration)},
                       {QStringLiteral("aspectRatio"), m_project->meta().value(QStringLiteral("aspectRatio")).toString(QStringLiteral("16:9"))},
                       {QStringLiteral("previousJobId"), t.value(QStringLiteral("remoteJobId")).toString()},
                       {QStringLiteral("previousProvider"), t.value(QStringLiteral("provider")).toString()}};
    return submit(key, Cap::VideoExtend, tr("Extend: %1 %2").arg(m_project->scene(scene).value(QStringLiteral("title")).toString(), take), b, params,
                  {{QStringLiteral("type"), QStringLiteral("take")}, {QStringLiteral("scene"), scene},
                   {QStringLiteral("parentTake"), take}, {QStringLiteral("extends"), take}, {QStringLiteral("instruction"), instruction}});
}

void Director::setSceneFrame(const QString &scene, const QString &which, const QString &rel, const QString &cutId)
{
    const auto s = SceneCuts::materialize(m_project->scene(scene));
    if (s.isEmpty() || (which != QLatin1String("first") && which != QLatin1String("last")))
        return;
    const QString cut = cutId.isEmpty() ? SceneCuts::current(s) : cutId;
    QJsonObject c = SceneCuts::find(s, cut);
    if (c.isEmpty())
        return;
    auto params = c.value(QStringLiteral("params")).toObject();
    const QString key = which + QStringLiteral("Frame");
    if (rel.isEmpty())
        params.remove(key);
    else
        params.insert(key, rel);
    c.insert(QStringLiteral("params"), params);
    m_project->setStepLabel(which == QLatin1String("first") ? tr("Set first frame") : tr("Set last frame"));
    m_project->saveScene(SceneCuts::replace(s, cut, c));
}

bool Director::frameToNextCut(const QString &scene, const QString &take, double time)
{
    const auto s = m_project->scene(scene);
    const QJsonArray cuts = SceneCuts::list(s);
    const int i = SceneCuts::indexOf(cuts, SceneCuts::of(s, m_project->take(scene, take)));
    if (i < 0 || i + 1 >= cuts.size()) {
        setError(tr("This is the scene's last cut."));
        return false;
    }
    const QString f = grabFrame(scene, take, time);
    if (f.isEmpty())
        return false;
    setSceneFrame(scene, QStringLiteral("first"), f, cuts[i + 1].toObject().value(QStringLiteral("id")).toString());
    return true;
}

QString Director::grabFrame(const QString &scene, const QString &take, double time)
{
    const auto t = m_project->take(scene, take);
    const QString video = m_project->containedAbs(t.value(QStringLiteral("video")).toString());
    if (video.isEmpty())
        return {};
    const QString rel = m_project->newFilePath(QStringLiteral("scenes/%1/frames").arg(scene), QStringLiteral("png"),
                                               QStringLiteral("%1-%2").arg(take).arg(qRound(time * 1000)));
    if (!m_media->thumbnail(video, m_project->abs(rel), std::max(0.0, time), 0)) {
        setError(tr("Could not grab that frame."));
        return {};
    }
    return rel;
}

bool Director::useLastFrameOfPreviousScene(const QString &scene)
{
    const auto tl = timeline();
    for (int i = 0; i < tl.size(); ++i) {
        if (tl[i].toMap().value(QStringLiteral("scene")).toString() != scene)
            continue;
        for (int j = i - 1; j >= 0; --j) {
            const auto clips = tl[j].toMap().value(QStringLiteral("clips")).toList();
            if (clips.isEmpty())
                continue;
            const auto last = clips.last().toMap();
            const QString frame = grabFrame(tl[j].toMap().value(QStringLiteral("scene")).toString(), last.value(QStringLiteral("take")).toString(),
                                            std::max(0.0, last.value(QStringLiteral("out")).toDouble() - 0.05));
            if (frame.isEmpty())
                return false;
            // The frame file lives with the previous scene; copy it next to this one.
            const QString mine = m_project->importFile(m_project->abs(frame), QStringLiteral("scenes/%1/frames").arg(scene), true);
            setSceneFrame(scene, QStringLiteral("first"), mine,
                          SceneCuts::list(m_project->scene(scene)).first().toObject().value(QStringLiteral("id")).toString());
            return !mine.isEmpty();
        }
        break;
    }
    setError(tr("There is no earlier scene with a clip to continue from."));
    return false;
}

bool Director::useLastFrameOfPreviousCut(const QString &scene, const QString &cutId)
{
    const auto s = m_project->scene(scene);
    const QJsonArray cuts = SceneCuts::list(s);
    const int i = SceneCuts::indexOf(cuts, cutId.isEmpty() ? SceneCuts::current(s) : cutId);
    if (i <= 0)
        return useLastFrameOfPreviousScene(scene);
    const QString take = cuts[i - 1].toObject().value(QStringLiteral("selectedTake")).toString();
    if (take.isEmpty()) {
        setError(tr("The previous cut has no chosen take yet."));
        return false;
    }
    const QString frame = grabFrame(scene, take, std::max(0.0, takeDuration(scene, take) - 0.05));
    if (frame.isEmpty())
        return false;
    setSceneFrame(scene, QStringLiteral("first"), frame, cuts[i].toObject().value(QStringLiteral("id")).toString());
    return true;
}

void Director::importSceneFrame(const QString &scene, const QString &which, const QString &fileUrl)
{
    const QString rel = m_project->importFile(pathFromUrl(fileUrl), QStringLiteral("scenes/%1/frames").arg(scene));
    if (rel.isEmpty()) {
        setError(m_project->lastError());
        return;
    }
    setSceneFrame(scene, which, rel);
}

// ===================================================================== undo / redo

void Director::undo()
{
    if (m_project->undo())
        emit toast(tr("Undone"), QStringLiteral("info"));
}

void Director::redo()
{
    if (m_project->redo())
        emit toast(tr("Redone"), QStringLiteral("info"));
}

void Director::cancelExport()
{
    if (m_exportTask)
        m_exportTask->cancel();
}

// ===================================================================== jobs

void Director::cancelJob(const QString &id) { m_jobs->cancel(id); }
void Director::retryJob(const QString &id)
{
    // A retry re-uploads the job's inputs; refuse anything that points outside the project.
    const Job *j = m_jobs->job(id);
    if (!j || !m_project->isOpen())
        return;
    QStringList files = j->refs();
    files << j->refVideo() << j->params().value(QStringLiteral("audioFile")).toString();
    for (const QString &f : files) {
        if (!f.isEmpty() && m_project->containedAbs(f).isEmpty()) {
            setError(tr("This job refers to files outside the project, so it cannot be retried."));
            return;
        }
    }
    m_jobs->retry(id);
}
void Director::removeJob(const QString &id) { m_jobs->remove(id); }
void Director::clearFinishedJobs() { m_jobs->clearFinished(); }

// ===================================================================== chat

QJsonArray Director::mcpChatTools()
{
    QJsonArray out;
    m_mcpToolNames.clear();
    for (McpProvider *p : m_registry->mcpProviders()) {
        if (!p->signedIn() && p->tools().isEmpty())
            continue;
        QString prefix = QStringLiteral("mcp_") + p->id();
        prefix.replace(QRegularExpression(QStringLiteral("[^A-Za-z0-9_]")), QStringLiteral("_"));
        for (const auto &tv : p->tools()) {
            const auto t = tv.toObject();
            const QString tool = t.value(QStringLiteral("name")).toString();
            QString name = prefix + QStringLiteral("__") + tool;
            name.replace(QRegularExpression(QStringLiteral("[^A-Za-z0-9_-]")), QStringLiteral("_"));
            name = name.left(64);
            m_mcpToolNames.insert(name, {p->id(), tool});
            QJsonObject schema = t.value(QStringLiteral("inputSchema")).toObject();
            if (schema.isEmpty())
                schema = {{QStringLiteral("type"), QStringLiteral("object")}, {QStringLiteral("properties"), QJsonObject{}}};
            out.append(QJsonObject{{QStringLiteral("type"), QStringLiteral("function")},
                                   {QStringLiteral("function"), QJsonObject{{QStringLiteral("name"), name},
                                                                             {QStringLiteral("description"), QStringLiteral("[%1] %2").arg(p->name(), t.value(QStringLiteral("description")).toString().left(900))},
                                                                             {QStringLiteral("parameters"), schema}}}});
        }
    }
    return out;
}

void Director::mcpSignIn(const QString &providerId)
{
    if (auto *p = qobject_cast<McpProvider *>(m_registry->provider(providerId)))
        p->signIn();
}

void Director::mcpSignOut(const QString &providerId)
{
    if (auto *p = qobject_cast<McpProvider *>(m_registry->provider(providerId)))
        p->signOut();
}

void Director::mcpSetToken(const QString &providerId, const QString &token)
{
    if (auto *p = qobject_cast<McpProvider *>(m_registry->provider(providerId)))
        p->setManualToken(token);
}

bool Director::addMcpServer(const QString &name, const QString &url)
{
    McpProvider::Config c;
    c.name = name.trimmed();
    c.url = url.trimmed();
    if (!m_registry->addMcpServer(c)) {
        setError(tr("Could not add the MCP server: check the name and URL."));
        return false;
    }
    m_secrets->load(m_registry->keyNames());
    return true;
}

void Director::removeMcpServer(const QString &providerId)
{
    for (Job *j : m_jobs->jobs())
        if (j->provider == providerId && j->isActive())
            m_jobs->cancel(j->id);
    if (auto *p = qobject_cast<McpProvider *>(m_registry->provider(providerId)))
        p->signOut();
    m_registry->removeMcpServer(providerId);
}

void Director::chatSend(const QString &text)
{
    m_chat->setModel(defaultModel(Cap::Chat));
    m_chat->send(text);
}

void Director::chatConfirm(const QString &callId, bool approve) { m_chat->confirm(callId, approve); }
void Director::chatStop() { m_chat->stop(); }
void Director::chatClear() { m_chat->clear(); }

QJsonArray Director::chatTools()
{
    const QJsonObject castItem{{QStringLiteral("type"), QStringLiteral("object")},
                               {QStringLiteral("properties"), QJsonObject{{QStringLiteral("character"), str(QStringLiteral("Character id"))},
                                                                          {QStringLiteral("outfit"), str(QStringLiteral("Outfit id (optional)"))}}}};
    const QJsonObject dialogueItem{{QStringLiteral("type"), QStringLiteral("object")},
                                   {QStringLiteral("properties"), QJsonObject{{QStringLiteral("character"), str(QStringLiteral("Character id"))},
                                                                              {QStringLiteral("line"), str(QStringLiteral("What they say"))}}}};
    const QJsonObject aliases{{QStringLiteral("type"), QStringLiteral("array")}, {QStringLiteral("items"), QJsonObject{{QStringLiteral("type"), QStringLiteral("string")}}}};
    const QJsonObject cast{{QStringLiteral("type"), QStringLiteral("array")}, {QStringLiteral("items"), castItem}};
    const QJsonObject dialogue{{QStringLiteral("type"), QStringLiteral("array")}, {QStringLiteral("items"), dialogueItem}};
    const QJsonObject cutItem{{QStringLiteral("type"), QStringLiteral("object")},
                              {QStringLiteral("properties"), QJsonObject{{QStringLiteral("title"), str(QStringLiteral("Short name, e.g. Badge close-up"))},
                                                                         {QStringLiteral("description"), str(QStringLiteral("This shot only, present tense"))},
                                                                         {QStringLiteral("duration"), QJsonObject{{QStringLiteral("type"), QStringLiteral("integer")},
                                                                                                                  {QStringLiteral("description"), QStringLiteral("Seconds")}}}}}};
    const QJsonObject cutsArg{{QStringLiteral("type"), QStringLiteral("array")}, {QStringLiteral("items"), cutItem},
                              {QStringLiteral("description"), QStringLiteral("The scene's shots in order. Fills existing cuts in order (keeping their takes) and adds the rest.")}};
    return {
        fn(QStringLiteral("get_project"), QStringLiteral("Returns the full project: vibe, characters, outfits, locations, scenes."), {}),
        fn(QStringLiteral("set_vibe"), QStringLiteral("Replaces the project's vibe (visual style description injected into every prompt)."),
           {{QStringLiteral("text"), str(QStringLiteral("The vibe description"))}}, {QStringLiteral("text")}),
        fn(QStringLiteral("create_character"), QStringLiteral("Creates a character. Description should cover physical appearance and default clothing."),
           {{kName, str(QStringLiteral("Display name"))}, {QStringLiteral("description"), str(QStringLiteral("Appearance"))}, {QStringLiteral("aliases"), aliases}},
           {kName, QStringLiteral("description")}),
        fn(QStringLiteral("update_character"), QStringLiteral("Updates a character's name, description or aliases."),
           {{QStringLiteral("character"), str(QStringLiteral("Character id"))}, {kName, str(QString())}, {QStringLiteral("description"), str(QString())}, {QStringLiteral("aliases"), aliases}},
           {QStringLiteral("character")}),
        fn(QStringLiteral("add_outfit"), QStringLiteral("Adds an outfit variant to a character."),
           {{QStringLiteral("character"), str(QStringLiteral("Character id"))}, {kName, str(QStringLiteral("Outfit name, e.g. Courtroom Attire"))}, {QStringLiteral("prompt"), str(QStringLiteral("What the outfit looks like"))}},
           {QStringLiteral("character"), kName, QStringLiteral("prompt")}),
        fn(QStringLiteral("create_location"), QStringLiteral("Creates a location (setting)."),
           {{kName, str(QString())}, {QStringLiteral("description"), str(QStringLiteral("What the place looks like"))}}, {kName, QStringLiteral("description")}),
        fn(QStringLiteral("update_location"), QStringLiteral("Updates a location."),
           {{QStringLiteral("location"), str(QStringLiteral("Location id"))}, {kName, str(QString())}, {QStringLiteral("description"), str(QString())}}, {QStringLiteral("location")}),
        fn(QStringLiteral("create_scene"), QStringLiteral("Creates a scene: a run of cuts (shots). Each cut gets its own takes."),
           {{QStringLiteral("title"), str(QString())}, {QStringLiteral("description"), str(QStringLiteral("What happens in the scene, present tense"))},
            {QStringLiteral("location"), str(QStringLiteral("Location id"))}, {QStringLiteral("cast"), cast}, {QStringLiteral("dialogue"), dialogue},
            {QStringLiteral("cuts"), cutsArg}},
           {QStringLiteral("title"), QStringLiteral("description")}),
        fn(QStringLiteral("update_scene"), QStringLiteral("Updates fields of a scene. Omitted fields are unchanged."),
           {{QStringLiteral("scene"), str(QStringLiteral("Scene id"))}, {QStringLiteral("title"), str(QString())}, {QStringLiteral("description"), str(QString())},
            {QStringLiteral("location"), str(QString())}, {QStringLiteral("cast"), cast}, {QStringLiteral("dialogue"), dialogue},
            {QStringLiteral("cuts"), cutsArg}},
           {QStringLiteral("scene")}),
        fn(QStringLiteral("preview_scene_prompt"), QStringLiteral("Returns the exact prompt and reference images that would be sent for a scene."),
           {{QStringLiteral("scene"), str(QStringLiteral("Scene id"))}}, {QStringLiteral("scene")}),
        fn(QStringLiteral("generate_character_sheet"), QStringLiteral("Generates a character style sheet image (costs money; the user confirms)."),
           {{QStringLiteral("character"), str(QStringLiteral("Character id"))}}, {QStringLiteral("character")}),
        fn(QStringLiteral("generate_outfit_sheet"), QStringLiteral("Generates an outfit variant of a character's sheet (costs money; the user confirms)."),
           {{QStringLiteral("character"), str(QStringLiteral("Character id"))}, {QStringLiteral("outfit"), str(QStringLiteral("Outfit id"))}},
           {QStringLiteral("character"), QStringLiteral("outfit")}),
        fn(QStringLiteral("generate_location_image"), QStringLiteral("Generates a reference image for a location (costs money; the user confirms)."),
           {{QStringLiteral("location"), str(QStringLiteral("Location id"))}}, {QStringLiteral("location")}),
        fn(QStringLiteral("generate_take"), QStringLiteral("Generates a video take for one cut of a scene (costs money; the user confirms)."),
           {{QStringLiteral("scene"), str(QStringLiteral("Scene id"))},
            {QStringLiteral("cut"), str(QStringLiteral("Cut id (e.g. cut-2) or number (1 = first); default: the cut the user is on"))}},
           {QStringLiteral("scene")}),
    };
}

QJsonObject Director::runTool(const QString &name, const QJsonObject &args)
{
    auto ok = [](QJsonObject extra = {}) { extra.insert(QStringLiteral("ok"), true); return extra; };
    auto err = [](const QString &m) { return QJsonObject{{QStringLiteral("ok"), false}, {QStringLiteral("error"), m}}; };
    if (!m_project->isOpen())
        return err(QStringLiteral("No project is open."));
    const MentionResolver resolver(m_project->characters());
    auto charId = [&](const QString &v) {
        if (!m_project->character(v).isEmpty())
            return v;
        return resolver.resolveCharacter(v);
    };
    auto locId = [&](const QString &v) {
        if (v.isEmpty() || !m_project->location(v).isEmpty())
            return v;
        for (const auto &l : m_project->locations())
            if (l.value(kName).toString().compare(v, Qt::CaseInsensitive) == 0)
                return l.value(kSlug).toString();
        return QString();
    };
    auto sceneId = [&](const QString &v) {
        if (!m_project->scene(v).isEmpty())
            return v;
        for (const auto &s : m_project->scenes())
            if (s.value(QStringLiteral("title")).toString().compare(v, Qt::CaseInsensitive) == 0)
                return s.value(kSlug).toString();
        return QString();
    };
    auto normCast = [&](const QJsonArray &in) {
        QJsonArray out;
        for (const auto &v : in) {
            const auto o = v.toObject();
            const QString c = charId(o.value(QStringLiteral("character")).toString());
            if (c.isEmpty())
                continue;
            const QString outfit = o.value(QStringLiteral("outfit")).toString();
            out.append(QJsonObject{{QStringLiteral("character"), c},
                                   {QStringLiteral("outfit"), outfit.isEmpty() ? QString() : resolver.resolveOutfit(c, outfit)}});
        }
        return out;
    };
    auto normDialogue = [&](const QJsonArray &in) {
        QJsonArray out;
        for (const auto &v : in) {
            const auto o = v.toObject();
            out.append(QJsonObject{{QStringLiteral("character"), charId(o.value(QStringLiteral("character")).toString())},
                                   {QStringLiteral("line"), o.value(QStringLiteral("line")).toString()}});
        }
        return out;
    };

    if (name == QLatin1String("get_project")) {
        QJsonArray chars, locs, scenes;
        for (const auto &c : m_project->characters()) {
            QJsonArray outfits;
            for (const auto &o : c.value(QStringLiteral("outfits")).toArray())
                outfits.append(QJsonObject{{QStringLiteral("id"), o.toObject().value(kSlug)}, {kName, o.toObject().value(kName)}, {QStringLiteral("prompt"), o.toObject().value(QStringLiteral("prompt"))},
                                           {QStringLiteral("hasSheet"), !o.toObject().value(QStringLiteral("sheet")).toString().isEmpty()}});
            chars.append(QJsonObject{{QStringLiteral("id"), c.value(kSlug)}, {kName, c.value(kName)}, {QStringLiteral("description"), c.value(QStringLiteral("description"))},
                                     {QStringLiteral("aliases"), c.value(QStringLiteral("aliases"))}, {QStringLiteral("hasSheet"), !c.value(QStringLiteral("sheet")).toString().isEmpty()},
                                     {QStringLiteral("outfits"), outfits}});
        }
        for (const auto &l : m_project->locations())
            locs.append(QJsonObject{{QStringLiteral("id"), l.value(kSlug)}, {kName, l.value(kName)}, {QStringLiteral("description"), l.value(QStringLiteral("description"))},
                                    {QStringLiteral("images"), l.value(QStringLiteral("refs")).toArray().size()}});
        for (const auto &s : m_project->scenes())
            scenes.append(QJsonObject{{QStringLiteral("id"), s.value(kSlug)}, {QStringLiteral("title"), s.value(QStringLiteral("title"))},
                                      {QStringLiteral("description"), s.value(QStringLiteral("description"))}, {QStringLiteral("location"), s.value(QStringLiteral("location"))},
                                      {QStringLiteral("cast"), s.value(QStringLiteral("cast"))}, {QStringLiteral("dialogue"), s.value(QStringLiteral("dialogue"))},
                                      {QStringLiteral("takes"), s.value(QStringLiteral("takes")).toArray().size()}});
        return ok({{QStringLiteral("name"), m_project->name()}, {QStringLiteral("vibe"), m_project->vibe().value(QStringLiteral("text"))},
                   {QStringLiteral("characters"), chars}, {QStringLiteral("locations"), locs}, {QStringLiteral("scenes"), scenes}});
    }
    if (name == QLatin1String("set_vibe")) {
        setVibeText(args.value(QStringLiteral("text")).toString());
        return ok();
    }
    if (name == QLatin1String("create_character")) {
        const QString slug = addCharacter(args.value(kName).toString());
        if (slug.isEmpty())
            return err(QStringLiteral("A name is required."));
        auto c = m_project->character(slug);
        c.insert(QStringLiteral("description"), args.value(QStringLiteral("description")).toString());
        if (args.contains(QStringLiteral("aliases")))
            c.insert(QStringLiteral("aliases"), args.value(QStringLiteral("aliases")).toArray());
        m_project->saveCharacter(c);
        return ok({{QStringLiteral("id"), slug}});
    }
    if (name == QLatin1String("update_character")) {
        const QString id = charId(args.value(QStringLiteral("character")).toString());
        if (id.isEmpty())
            return err(QStringLiteral("Unknown character."));
        updateCharacter(id, args.toVariantMap());
        return ok({{QStringLiteral("id"), id}});
    }
    if (name == QLatin1String("add_outfit")) {
        const QString id = charId(args.value(QStringLiteral("character")).toString());
        if (id.isEmpty())
            return err(QStringLiteral("Unknown character."));
        const QString o = addOutfit(id, args.value(kName).toString(), args.value(QStringLiteral("prompt")).toString());
        return o.isEmpty() ? err(QStringLiteral("Could not add the outfit.")) : ok({{QStringLiteral("id"), o}});
    }
    if (name == QLatin1String("create_location")) {
        const QString slug = addLocation(args.value(kName).toString());
        if (slug.isEmpty())
            return err(QStringLiteral("A name is required."));
        updateLocation(slug, {{QStringLiteral("description"), args.value(QStringLiteral("description")).toString()}});
        return ok({{QStringLiteral("id"), slug}});
    }
    if (name == QLatin1String("update_location")) {
        const QString id = locId(args.value(QStringLiteral("location")).toString());
        if (id.isEmpty())
            return err(QStringLiteral("Unknown location."));
        updateLocation(id, args.toVariantMap());
        return ok({{QStringLiteral("id"), id}});
    }
    if (name == QLatin1String("create_scene") || name == QLatin1String("update_scene")) {
        QString slug;
        if (name == QLatin1String("create_scene")) {
            slug = addScene(args.value(QStringLiteral("title")).toString());
        } else {
            slug = sceneId(args.value(QStringLiteral("scene")).toString());
            if (slug.isEmpty())
                return err(QStringLiteral("Unknown scene."));
        }
        auto s = m_project->scene(slug);
        if (args.contains(QStringLiteral("title")))
            s.insert(QStringLiteral("title"), args.value(QStringLiteral("title")).toString());
        if (args.contains(QStringLiteral("description")))
            s.insert(QStringLiteral("description"), args.value(QStringLiteral("description")).toString());
        if (args.contains(QStringLiteral("location")))
            s.insert(QStringLiteral("location"), locId(args.value(QStringLiteral("location")).toString()));
        if (args.contains(QStringLiteral("cast")))
            s.insert(QStringLiteral("cast"), normCast(args.value(QStringLiteral("cast")).toArray()));
        if (args.contains(QStringLiteral("dialogue")))
            s.insert(QStringLiteral("dialogue"), normDialogue(args.value(QStringLiteral("dialogue")).toArray()));
        if (args.contains(QStringLiteral("cuts"))) {
            // Given cuts fill the scene's cuts in order (keeping their takes); extra ones are added.
            s = SceneCuts::materialize(s);
            QJsonArray cuts = s.value(QStringLiteral("cuts")).toArray();
            const QJsonArray given = args.value(QStringLiteral("cuts")).toArray();
            for (int i = 0; i < given.size(); ++i) {
                const auto g = given[i].toObject();
                QJsonObject c = i < cuts.size() ? cuts[i].toObject()
                                                : QJsonObject{{QStringLiteral("id"), SceneCuts::newId(cuts)}, {QStringLiteral("params"), QJsonObject()},
                                                              {QStringLiteral("selectedTake"), QString()}};
                c.insert(QStringLiteral("title"), g.value(QStringLiteral("title")).toString());
                c.insert(QStringLiteral("description"), g.value(QStringLiteral("description")).toString());
                if (g.value(QStringLiteral("duration")).toInt() > 0)
                    c.insert(QStringLiteral("params"), QJsonObject{{QStringLiteral("duration"), g.value(QStringLiteral("duration")).toInt()}});
                if (i < cuts.size())
                    cuts[i] = c;
                else
                    cuts.append(c);
            }
            s.insert(QStringLiteral("cuts"), cuts);
        }
        m_project->saveScene(s);
        setCurrentScene(slug);
        return ok({{QStringLiteral("id"), slug}, {QStringLiteral("cuts"), SceneCuts::list(m_project->scene(slug))}});
    }
    if (name == QLatin1String("preview_scene_prompt")) {
        const QString id = sceneId(args.value(QStringLiteral("scene")).toString());
        if (id.isEmpty())
            return err(QStringLiteral("Unknown scene."));
        const auto b = composeScene(id);
        QJsonArray refs;
        for (const auto &r : b.value(QStringLiteral("refs")).toList())
            refs.append(r.toMap().value(QStringLiteral("label")).toString());
        return ok({{QStringLiteral("prompt"), b.value(QStringLiteral("text")).toString()}, {QStringLiteral("referenceImages"), refs},
                   {QStringLiteral("warnings"), QJsonArray::fromVariantList(b.value(QStringLiteral("warnings")).toList())}});
    }
    auto jobResult = [&](const QString &id) {
        return id.isEmpty() ? err(m_lastError.isEmpty() ? QStringLiteral("Could not start the job.") : m_lastError)
                            : ok({{QStringLiteral("jobId"), id}, {QStringLiteral("note"), QStringLiteral("Generation started; results appear in the project when done.")}});
    };
    if (name == QLatin1String("generate_character_sheet")) {
        const QString id = charId(args.value(QStringLiteral("character")).toString());
        return id.isEmpty() ? err(QStringLiteral("Unknown character.")) : jobResult(generateCharacterSheet(id));
    }
    if (name == QLatin1String("generate_outfit_sheet")) {
        const QString c = charId(args.value(QStringLiteral("character")).toString());
        const QString o = resolver.resolveOutfit(c, args.value(QStringLiteral("outfit")).toString());
        return (c.isEmpty() || o.isEmpty()) ? err(QStringLiteral("Unknown character or outfit.")) : jobResult(generateOutfitSheet(c, o));
    }
    if (name == QLatin1String("generate_location_image")) {
        const QString id = locId(args.value(QStringLiteral("location")).toString());
        return id.isEmpty() ? err(QStringLiteral("Unknown location.")) : jobResult(generateLocationImage(id));
    }
    if (name == QLatin1String("generate_take")) {
        const QString id = sceneId(args.value(QStringLiteral("scene")).toString());
        if (id.isEmpty())
            return err(QStringLiteral("Unknown scene."));
        const QJsonArray cuts = SceneCuts::list(m_project->scene(id));
        QString cut = args.value(QStringLiteral("cut")).toVariant().toString();
        bool isNumber = false;
        const int n = cut.toInt(&isNumber);
        if (isNumber)
            cut = n >= 1 && n <= cuts.size() ? cuts[n - 1].toObject().value(QStringLiteral("id")).toString() : QString(QStringLiteral("?"));
        if (!cut.isEmpty() && SceneCuts::indexOf(cuts, cut) < 0)
            return err(QStringLiteral("Unknown cut."));
        return jobResult(generateTake(id, {}, {}, cut));
    }
    return err(QStringLiteral("Unknown tool %1").arg(name));
}

// ===================================================================== dictation

void Director::startDictation(const QString &field)
{
    if (m_dictating)
        return;
    if (!m_recorder) {
        m_captureSession = new QMediaCaptureSession(this);
        m_audioInput = new QAudioInput(this);
        m_recorder = new QMediaRecorder(this);
        m_captureSession->setAudioInput(m_audioInput);
        m_captureSession->setRecorder(m_recorder);
        QMediaFormat format;
        format.setFileFormat(QMediaFormat::Wave);
        format.setAudioCodec(QMediaFormat::AudioCodec::Wave);
        if (!format.isSupported(QMediaFormat::Encode)) {
            format.setFileFormat(QMediaFormat::Mpeg4Audio);
            format.setAudioCodec(QMediaFormat::AudioCodec::AAC);
        }
        m_recorder->setMediaFormat(format);
        m_recorder->setQuality(QMediaRecorder::HighQuality);
        connect(m_recorder, &QMediaRecorder::errorOccurred, this, [this](QMediaRecorder::Error, const QString &msg) {
            m_dictating = false;
            m_dictationField.clear(); // so the following StoppedState does not submit anything
            emit dictationChanged();
            setError(tr("Microphone: %1").arg(msg));
        });
        connect(m_recorder, &QMediaRecorder::recorderStateChanged, this, [this](QMediaRecorder::RecorderState st) {
            if (st != QMediaRecorder::StoppedState || m_dictationField.isEmpty())
                return;
            const QString file = m_recorder->actualLocation().toLocalFile();
            const QString field = m_dictationField;
            m_dictationField.clear();
            m_dictating = false;
            emit dictationChanged();
            if (!QFileInfo::exists(file)) {
                setError(tr("Nothing was recorded."));
                return;
            }
            PromptBundle b;
            submit(defaultModel(Cap::Stt), Cap::Stt, tr("Dictation"), b, {{QStringLiteral("audioFile"), file}},
                   {{QStringLiteral("type"), QStringLiteral("transcribe")}, {QStringLiteral("field"), field}});
        });
    }
    const QString dir = m_project->isOpen() ? m_project->abs(QStringLiteral(".director/dictation"))
                                            : QDir::temp().filePath(QStringLiteral("director-dictation"));
    QDir().mkpath(dir);
    m_recorder->setOutputLocation(QUrl::fromLocalFile(QDir(dir).filePath(timestampId())));
    m_dictationField = field;
    m_dictating = true;
    m_recorder->record();
    emit dictationChanged();
}

void Director::stopDictation()
{
    if (m_recorder && m_dictating)
        m_recorder->stop();
}

} // namespace director

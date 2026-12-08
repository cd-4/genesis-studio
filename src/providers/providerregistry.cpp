// SPDX-License-Identifier: MIT
#include "providerregistry.h"

#include "../core/jsonio.h"
#include "../core/slug.h"
#include "elevenlabsprovider.h"
#include "googleprovider.h"
#include "mockprovider.h"
#include "openrouterprovider.h"
#include "runwareprovider.h"
#include "runwayprovider.h"
#include "xaiprovider.h"

namespace director {

ProviderRegistry::ProviderRegistry(QNetworkAccessManager *nam, SecretStore *secrets, MediaService *media,
                                   QObject *parent)
    : QObject(parent)
    , m_nam(nam)
    , m_secrets(secrets)
    , m_media(media)
{
    add(new OpenRouterProvider(nam, secrets, this));
    add(new GoogleProvider(nam, secrets, this));
    add(new XaiProvider(nam, secrets, this));
    add(new RunwareProvider(nam, secrets, this));
    add(new RunwayProvider(nam, secrets, this));
    add(new ElevenLabsProvider(nam, secrets, this));
    McpProvider::Config artlist;
    artlist.id = QStringLiteral("artlist");
    artlist.name = QStringLiteral("Artlist (MCP)");
    artlist.url = QStringLiteral("https://mcp.artlist.io/mcp");
    artlist.description = tr("Artlist's AI image, video and voiceover generation through its hosted MCP server. "
                             "Sign in with your Artlist account; generations use your Artlist credits.");
    artlist.clientMetadataUrl = QStringLiteral("https://cd-4.github.io/genesis-studio/oauth/client-metadata.json");
    artlist.builtIn = true;
    add(new McpProvider(artlist, nam, secrets, this));
    add(new MockProvider(nam, secrets, media, this));
}

void ProviderRegistry::add(Provider *p)
{
    m_providers << p;
    connect(p, &Provider::modelsChanged, this, &ProviderRegistry::changed);
    connect(p, &Provider::voicesChanged, this, &ProviderRegistry::changed);
    connect(p, &Provider::message, this, &ProviderRegistry::message);
    if (auto *m = qobject_cast<McpProvider *>(p))
        connect(m, &McpProvider::authChanged, this, &ProviderRegistry::changed);
}

void ProviderRegistry::load(const QString &configPath)
{
    m_configPath = configPath;
    const auto cfg = readJsonObject(configPath);
    for (const auto &v : cfg.value(QStringLiteral("customProviders")).toArray()) {
        const auto c = OpenAICompatProvider::Config::fromJson(v.toObject());
        if (!c.id.isEmpty() && !provider(c.id))
            add(new OpenAICompatProvider(c, m_nam, m_secrets, this));
    }
    for (const auto &v : cfg.value(QStringLiteral("mcpServers")).toArray()) {
        auto c = McpProvider::Config::fromJson(v.toObject());
        if (c.clientMetadataUrl.isEmpty())
            c.clientMetadataUrl = QStringLiteral("https://cd-4.github.io/genesis-studio/oauth/client-metadata.json");
        if (!c.id.isEmpty() && !c.url.isEmpty() && !provider(c.id))
            add(new McpProvider(c, m_nam, m_secrets, this));
    }
    const auto models = cfg.value(QStringLiteral("customModels")).toObject();
    for (auto it = models.begin(); it != models.end(); ++it) {
        auto *p = provider(it.key());
        if (!p)
            continue;
        QList<ModelInfo> list;
        for (const auto &m : it.value().toArray())
            list << ModelInfo::fromJson(m.toObject());
        p->setCustomModels(list);
    }
    emit changed();
}

bool ProviderRegistry::save() const
{
    if (m_configPath.isEmpty())
        return false;
    QJsonArray custom;
    for (const auto &c : customProviders())
        custom.append(c.toJson());
    QJsonObject models;
    for (auto *p : m_providers) {
        if (p->customModels().isEmpty())
            continue;
        QJsonArray arr;
        for (const auto &m : p->customModels())
            arr.append(m.toJson());
        models.insert(p->id(), arr);
    }
    QJsonArray mcp;
    for (auto *p : mcpProviders())
        if (!p->config().builtIn)
            mcp.append(p->config().toJson());
    return writeJsonObject(m_configPath, {{QStringLiteral("customProviders"), custom},
                                          {QStringLiteral("mcpServers"), mcp},
                                          {QStringLiteral("customModels"), models}});
}

Provider *ProviderRegistry::provider(const QString &id) const
{
    for (auto *p : m_providers)
        if (p->id() == id)
            return p;
    return nullptr;
}

QStringList ProviderRegistry::keyNames() const
{
    QStringList out;
    for (auto *p : m_providers)
        if (p->needsKey())
            out << p->keyName();
    return out;
}

QList<ModelInfo> ProviderRegistry::models() const
{
    QList<ModelInfo> out;
    for (auto *p : m_providers)
        out << p->models();
    return out;
}

QList<ModelInfo> ProviderRegistry::modelsFor(const QString &capability) const
{
    QList<ModelInfo> out;
    for (const auto &m : models())
        if (m.has(capability))
            out << m;
    return out;
}

ModelInfo ProviderRegistry::model(const QString &key) const
{
    const auto [pid, mid] = splitModelKey(key);
    if (auto *p = provider(pid))
        return p->model(mid);
    ModelInfo unknown;
    unknown.provider = pid;
    unknown.id = mid;
    return unknown;
}

QString ProviderRegistry::suggest(const QString &capability) const
{
    QString fallback;
    bool anyReal = false;
    for (auto *p : m_providers) {
        if (p->id() != QLatin1String("mock") && p->ready())
            anyReal = true;
        for (const auto &m : p->models()) {
            if (!m.has(capability))
                continue;
            if (p->id() != QLatin1String("mock") && p->ready())
                return m.key();
            if (fallback.isEmpty() && p->id() == QLatin1String("mock"))
                fallback = m.key();
        }
    }
    // The mock (which fakes results) is only a stand-in before any provider is connected: once
    // one is, a capability none of them offers has no default rather than a fake one.
    return anyReal ? QString() : fallback;
}

bool ProviderRegistry::addCustomProvider(const OpenAICompatProvider::Config &config)
{
    OpenAICompatProvider::Config c = config;
    if (c.name.trimmed().isEmpty() || c.baseUrl.trimmed().isEmpty())
        return false;
    if (c.id.isEmpty())
        c.id = uniqueSlug(c.name, [this](const QString &s) { return provider(s) != nullptr; });
    if (provider(c.id))
        return false;
    add(new OpenAICompatProvider(c, m_nam, m_secrets, this));
    save();
    emit changed();
    return true;
}

bool ProviderRegistry::removeCustomProvider(const QString &id)
{
    for (int i = 0; i < m_providers.size(); ++i) {
        if (m_providers[i]->id() == id && qobject_cast<OpenAICompatProvider *>(m_providers[i])) {
            // Not deleted: network callbacks that are still in flight may reference it. It stays
            // parented to the registry and is freed with it.
            Provider *p = m_providers.takeAt(i);
            p->disconnect(this);
            save();
            emit changed();
            return true;
        }
    }
    return false;
}

QList<OpenAICompatProvider::Config> ProviderRegistry::customProviders() const
{
    QList<OpenAICompatProvider::Config> out;
    for (auto *p : m_providers)
        if (auto *c = qobject_cast<OpenAICompatProvider *>(p))
            out << c->config();
    return out;
}

bool ProviderRegistry::addMcpServer(const McpProvider::Config &config)
{
    McpProvider::Config c = config;
    if (c.name.trimmed().isEmpty() || !QUrl(c.url).isValid() || !c.url.startsWith(QLatin1String("http")))
        return false;
    if (c.id.isEmpty())
        c.id = uniqueSlug(c.name, [this](const QString &s) { return provider(s) != nullptr; });
    if (provider(c.id))
        return false;
    if (c.clientMetadataUrl.isEmpty())
        c.clientMetadataUrl = QStringLiteral("https://cd-4.github.io/genesis-studio/oauth/client-metadata.json");
    add(new McpProvider(c, m_nam, m_secrets, this));
    save();
    emit changed();
    return true;
}

bool ProviderRegistry::removeMcpServer(const QString &id)
{
    for (int i = 0; i < m_providers.size(); ++i) {
        auto *p = qobject_cast<McpProvider *>(m_providers[i]);
        if (p && p->id() == id && !p->config().builtIn) {
            m_providers.removeAt(i);
            p->disconnect(this); // kept alive: in-flight callbacks may still reference it
            save();
            emit changed();
            return true;
        }
    }
    return false;
}

QList<McpProvider *> ProviderRegistry::mcpProviders() const
{
    QList<McpProvider *> out;
    for (auto *p : m_providers)
        if (auto *m = qobject_cast<McpProvider *>(p))
            out << m;
    return out;
}

bool ProviderRegistry::addCustomModel(const QString &providerId, const ModelInfo &model)
{
    auto *p = provider(providerId);
    if (!p || model.id.trimmed().isEmpty())
        return false;
    auto list = p->customModels();
    list.removeIf([&](const ModelInfo &m) { return m.id == model.id; });
    list << model;
    p->setCustomModels(list);
    save();
    return true;
}

bool ProviderRegistry::removeCustomModel(const QString &providerId, const QString &modelId)
{
    auto *p = provider(providerId);
    if (!p)
        return false;
    auto list = p->customModels();
    if (list.removeIf([&](const ModelInfo &m) { return m.id == modelId; }) == 0)
        return false;
    p->setCustomModels(list);
    save();
    return true;
}

void ProviderRegistry::refreshAll()
{
    for (auto *p : m_providers) {
        p->refreshModels();
        p->refreshVoices();
    }
}

} // namespace director

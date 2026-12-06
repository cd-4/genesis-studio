// SPDX-License-Identifier: MIT
#pragma once

#include "modelinfo.h"
#include "mcpprovider.h"
#include "openaicompatprovider.h"

#include <QList>
#include <QObject>
#include <QPointer>

class QNetworkAccessManager;

namespace director {

class MediaService;
class Provider;
class SecretStore;

// Owns every provider adapter and the user's provider configuration (custom OpenAI-compatible
// servers and extra model ids), stored as JSON in the user config dir.
class ProviderRegistry : public QObject
{
    Q_OBJECT
public:
    ProviderRegistry(QNetworkAccessManager *nam, SecretStore *secrets, MediaService *media,
                     QObject *parent = nullptr);

    // Loads providers.json from `path` (and registers built-in + custom providers).
    void load(const QString &configPath);
    bool save() const;

    QList<Provider *> providers() const { return m_providers; }
    Provider *provider(const QString &id) const;
    QStringList keyNames() const;

    QList<ModelInfo> models() const;
    QList<ModelInfo> modelsFor(const QString &capability) const;
    // "provider:model". Unknown ids give a ModelInfo with empty caps.
    ModelInfo model(const QString &key) const;
    // First usable model for a capability, preferring providers with keys and non-mock.
    QString suggest(const QString &capability) const;

    bool addCustomProvider(const OpenAICompatProvider::Config &config);
    bool removeCustomProvider(const QString &id);
    QList<OpenAICompatProvider::Config> customProviders() const;

    bool addMcpServer(const McpProvider::Config &config);
    bool removeMcpServer(const QString &id);
    QList<McpProvider *> mcpProviders() const;

    bool addCustomModel(const QString &providerId, const ModelInfo &model);
    bool removeCustomModel(const QString &providerId, const QString &modelId);

    void refreshAll();

signals:
    void changed();
    void message(const QString &text);

private:
    void add(Provider *p);

    QNetworkAccessManager *m_nam;
    SecretStore *m_secrets;
    MediaService *m_media;
    QString m_configPath;
    QList<Provider *> m_providers;
};

} // namespace director

// SPDX-License-Identifier: MIT
#pragma once

#include <QHash>
#include <QObject>
#include <QStringList>

namespace director {

// API keys. Stored in the OS keychain (macOS Keychain, Windows Credential Manager,
// Secret Service/KWallet on Linux) through QtKeychain when built with it. Values are cached
// in memory after load(). An environment variable DIRECTOR_KEY_<NAME> (e.g.
// DIRECTOR_KEY_OPENROUTER) overrides the stored value, which is handy for CI and scripts.
// Keys are never written into a project folder.
class SecretStore : public QObject
{
    Q_OBJECT
public:
    explicit SecretStore(QObject *parent = nullptr);

    // Asynchronously loads the given names from the keychain; emits loaded() when done.
    void load(const QStringList &names);
    QString get(const QString &name) const;
    bool has(const QString &name) const { return !get(name).isEmpty(); }
    void set(const QString &name, const QString &value); // empty value deletes
    bool usesKeychain() const;
    QString backendName() const;

    static QString envName(const QString &name);
    // The provider's own conventional variable, e.g. RUNWARE_API_KEY; empty if there is none.
    static QStringList commonEnvNames(const QString &name);
    // The key from DIRECTOR_KEY_<NAME>, or the provider's conventional variable when no key is
    // stored in the keychain. Empty if neither is set.
    QString fromEnvironment(const QString &name) const;

signals:
    void changed(const QString &name);
    void loaded();
    void error(const QString &message);

private:
    QHash<QString, QString> m_cache;
    int m_pending = 0;
};

} // namespace director

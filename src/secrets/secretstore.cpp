// SPDX-License-Identifier: MIT
#include "secretstore.h"

#include <QHash>
#include <QSettings>
#include <QTimer>

#ifdef DIRECTOR_HAVE_KEYCHAIN
#include <qt6keychain/keychain.h>
#endif

namespace director {

namespace {
const QString kService = QStringLiteral("io.github.cd-4.director");
}

SecretStore::SecretStore(QObject *parent)
    : QObject(parent)
{
}

QString SecretStore::envName(const QString &name)
{
    QString n = name.toUpper();
    for (QChar &c : n)
        if (!c.isLetterOrNumber())
            c = QLatin1Char('_');
    return QStringLiteral("DIRECTOR_KEY_") + n;
}

bool SecretStore::usesKeychain() const
{
#ifdef DIRECTOR_HAVE_KEYCHAIN
    return true;
#else
    return false;
#endif
}

QString SecretStore::backendName() const
{
#ifdef DIRECTOR_HAVE_KEYCHAIN
    return tr("system keychain");
#else
    return tr("local settings file (built without keychain support)");
#endif
}

QStringList SecretStore::commonEnvNames(const QString &name)
{
    static const QHash<QString, QStringList> names{
        {QStringLiteral("openrouter"), {QStringLiteral("OPENROUTER_API_KEY")}},
        {QStringLiteral("google"), {QStringLiteral("GEMINI_API_KEY"), QStringLiteral("GOOGLE_API_KEY")}},
        {QStringLiteral("xai"), {QStringLiteral("XAI_API_KEY")}},
        {QStringLiteral("runware"), {QStringLiteral("RUNWARE_API_KEY")}},
        {QStringLiteral("runway"), {QStringLiteral("RUNWAYML_API_SECRET")}},
        {QStringLiteral("elevenlabs"), {QStringLiteral("ELEVENLABS_API_KEY")}},
    };
    return names.value(name);
}

QString SecretStore::fromEnvironment(const QString &name) const
{
    const QByteArray env = qgetenv(envName(name).toUtf8().constData());
    if (!env.isEmpty())
        return QString::fromUtf8(env).trimmed();
    if (!m_cache.value(name).isEmpty())
        return {};
    for (const QString &var : commonEnvNames(name)) {
        const QByteArray v = qgetenv(var.toUtf8().constData());
        if (!v.isEmpty())
            return QString::fromUtf8(v).trimmed();
    }
    return {};
}

// DIRECTOR_KEY_<NAME> overrides everything; a key saved in Preferences beats the provider's
// conventional variable (RUNWARE_API_KEY…).
QString SecretStore::get(const QString &name) const
{
    const QString env = fromEnvironment(name);
    return env.isEmpty() ? m_cache.value(name) : env;
}

namespace {
// DIRECTOR_SECRETS_MEMORY=1 keeps keys in memory only (the test suite uses it, so tests never read
// or overwrite the keys saved by the real app).
bool memoryOnly()
{
    return qEnvironmentVariableIntValue("DIRECTOR_SECRETS_MEMORY") == 1;
}
} // namespace

void SecretStore::load(const QStringList &names)
{
    if (memoryOnly()) {
        QTimer::singleShot(0, this, &SecretStore::loaded);
        return;
    }
#ifdef DIRECTOR_HAVE_KEYCHAIN
    if (names.isEmpty()) {
        QTimer::singleShot(0, this, &SecretStore::loaded);
        return;
    }
    m_pending += int(names.size());
    for (const QString &name : names) {
        auto *job = new QKeychain::ReadPasswordJob(kService, this);
        job->setAutoDelete(true);
        job->setKey(name);
        connect(job, &QKeychain::Job::finished, this, [this, job, name] {
            if (job->error() == QKeychain::NoError)
                m_cache.insert(name, job->textData());
            else if (job->error() != QKeychain::EntryNotFound)
                emit error(tr("Keychain: %1").arg(job->errorString()));
            if (--m_pending == 0)
                emit loaded();
        });
        job->start();
    }
#else
    QSettings s;
    s.beginGroup(QStringLiteral("secrets"));
    for (const QString &name : names) {
        const QString v = s.value(name).toString();
        if (!v.isEmpty())
            m_cache.insert(name, v);
    }
    QTimer::singleShot(0, this, &SecretStore::loaded);
#endif
}

void SecretStore::set(const QString &name, const QString &value)
{
    const QString v = value.trimmed();
    if (v.isEmpty())
        m_cache.remove(name);
    else
        m_cache.insert(name, v);
    if (memoryOnly()) {
        emit changed(name);
        return;
    }
#ifdef DIRECTOR_HAVE_KEYCHAIN
    if (v.isEmpty()) {
        auto *job = new QKeychain::DeletePasswordJob(kService, this);
        job->setAutoDelete(true);
        job->setKey(name);
        job->start();
    } else {
        auto *job = new QKeychain::WritePasswordJob(kService, this);
        job->setAutoDelete(true);
        job->setKey(name);
        job->setTextData(v);
        connect(job, &QKeychain::Job::finished, this, [this, job] {
            if (job->error() != QKeychain::NoError)
                emit error(tr("Could not save the key to the keychain: %1").arg(job->errorString()));
        });
        job->start();
    }
#else
    QSettings s;
    s.beginGroup(QStringLiteral("secrets"));
    if (v.isEmpty())
        s.remove(name);
    else
        s.setValue(name, v);
#endif
    emit changed(name);
}

} // namespace director

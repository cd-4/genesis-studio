// SPDX-License-Identifier: MIT
#include "templatestore.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>

namespace director {

namespace {
QString readText(const QString &path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text))
        return {};
    return QString::fromUtf8(f.readAll());
}

bool validName(const QString &name)
{
    return !name.isEmpty() && !name.contains(QLatin1Char('/')) && !name.contains(QLatin1Char('\\'))
           && !name.contains(QLatin1String(".."));
}
} // namespace

QStringList TemplateStore::builtInNames()
{
    return QDir(QStringLiteral(":/templates")).entryList(QDir::Files, QDir::Name);
}

QString TemplateStore::projectPath(const QString &name) const
{
    return m_projectRoot.isEmpty() ? QString()
                                   : QDir(m_projectRoot).filePath(QStringLiteral("templates/") + name);
}

QString TemplateStore::userPath(const QString &name) const
{
    return m_userDir.isEmpty() ? QString() : QDir(m_userDir).filePath(QStringLiteral("templates/") + name);
}

QString TemplateStore::load(const QString &name) const
{
    if (!validName(name))
        return {};
    for (const QString &p : {projectPath(name), userPath(name)})
        if (!p.isEmpty() && QFileInfo::exists(p))
            return readText(p);
    return builtIn(name);
}

QString TemplateStore::builtIn(const QString &name) const
{
    return validName(name) ? readText(QStringLiteral(":/templates/") + name) : QString();
}

QString TemplateStore::source(const QString &name) const
{
    if (!projectPath(name).isEmpty() && QFileInfo::exists(projectPath(name)))
        return QStringLiteral("project");
    if (!userPath(name).isEmpty() && QFileInfo::exists(userPath(name)))
        return QStringLiteral("user");
    return QStringLiteral("built-in");
}

bool TemplateStore::saveOverride(const QString &name, const QString &text, bool perProject)
{
    const QString path = perProject ? projectPath(name) : userPath(name);
    if (!validName(name) || path.isEmpty())
        return false;
    QDir().mkpath(QFileInfo(path).absolutePath());
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text))
        return false;
    f.write(text.toUtf8());
    return f.commit();
}

bool TemplateStore::resetOverride(const QString &name, bool perProject)
{
    const QString path = perProject ? projectPath(name) : userPath(name);
    return !path.isEmpty() && validName(name) && QFile::remove(path);
}

} // namespace director

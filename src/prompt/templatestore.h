// SPDX-License-Identifier: MIT
#pragma once

#include <QString>
#include <QStringList>

namespace director {

// Finds prompt templates. Lookup order (first hit wins):
//   1. <project>/templates/<name>      per-project override
//   2. <user config>/templates/<name>  user override
//   3. :/templates/<name>              built-in
class TemplateStore
{
public:
    static QStringList builtInNames();

    void setProjectRoot(const QString &root) { m_projectRoot = root; }
    void setUserDir(const QString &dir) { m_userDir = dir; }

    QString load(const QString &name) const;
    QString builtIn(const QString &name) const;
    // Where `load` found it: "project", "user" or "built-in".
    QString source(const QString &name) const;

    bool saveOverride(const QString &name, const QString &text, bool perProject);
    bool resetOverride(const QString &name, bool perProject);

private:
    QString projectPath(const QString &name) const;
    QString userPath(const QString &name) const;

    QString m_projectRoot;
    QString m_userDir;
};

} // namespace director

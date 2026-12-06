// SPDX-License-Identifier: MIT
#include "jsonio.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QSaveFile>

namespace director {

QJsonObject readJsonObject(const QString &path, QString *error)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        if (error)
            *error = QStringLiteral("Cannot open %1: %2").arg(path, f.errorString());
        return {};
    }
    QJsonParseError pe;
    const auto doc = QJsonDocument::fromJson(f.readAll(), &pe);
    if (pe.error != QJsonParseError::NoError || !doc.isObject()) {
        if (error)
            *error = QStringLiteral("Invalid JSON in %1: %2").arg(path, pe.errorString());
        return {};
    }
    return doc.object();
}

bool writeJsonObject(const QString &path, const QJsonObject &obj, QString *error)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly)) {
        if (error)
            *error = QStringLiteral("Cannot write %1: %2").arg(path, f.errorString());
        return false;
    }
    f.write(QJsonDocument(obj).toJson(QJsonDocument::Indented));
    if (!f.commit()) {
        if (error)
            *error = QStringLiteral("Cannot save %1: %2").arg(path, f.errorString());
        return false;
    }
    return true;
}

QStringList toStringList(const QJsonArray &arr)
{
    QStringList out;
    out.reserve(arr.size());
    for (const auto &v : arr)
        out << v.toString();
    return out;
}

QJsonArray toJsonArray(const QStringList &list)
{
    QJsonArray out;
    for (const auto &s : list)
        out.append(s);
    return out;
}

QString nowIso()
{
    return QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs);
}

QString timestampId()
{
    return QDateTime::currentDateTimeUtc().toString(QStringLiteral("yyyyMMdd-HHmmss-zzz"));
}

} // namespace director

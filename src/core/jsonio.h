// SPDX-License-Identifier: MIT
#pragma once

#include <QJsonArray>
#include <QJsonObject>
#include <QString>
#include <QStringList>

namespace director {

// Reads a JSON object from disk. Returns an empty object if the file is missing or invalid;
// `error` (optional) receives a description in that case.
QJsonObject readJsonObject(const QString &path, QString *error = nullptr);

// Writes atomically (QSaveFile), creating parent directories. Indented for human readability.
bool writeJsonObject(const QString &path, const QJsonObject &obj, QString *error = nullptr);

QStringList toStringList(const QJsonArray &arr);
QJsonArray toJsonArray(const QStringList &list);

// ISO-8601 UTC timestamp for "createdAt" style fields.
QString nowIso();

// Compact, filesystem-safe timestamp, e.g. 20261205-215301-123.
QString timestampId();

} // namespace director

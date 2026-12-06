// SPDX-License-Identifier: MIT
#pragma once

#include <QJsonArray>
#include <QJsonObject>
#include <QString>

namespace director {

// A scene's cut: an ordered list of clips, each a range of one of the scene's takes.
//   { "id": "c1a2b3", "take": "take-002", "in": 0.5, "out": 3.2 }   (out < 0 = end of take)
// A scene without explicit clips uses its selected take, trimmed to the take's in/out points.
// All functions are pure: they return the new list and leave the input untouched.
namespace Cut {

QString newId();
QJsonObject makeClip(const QString &take, double in = 0, double out = -1);

// The scene's effective cut. `takes` are the scene's take objects (with "id", "in", "out").
QJsonArray effective(const QJsonObject &scene, const QJsonArray &takes);
bool isImplicit(const QJsonObject &scene);

int indexOf(const QJsonArray &clips, const QString &clipId);
// `out` resolved against the take duration (seconds); returns the clip's playable length.
double length(const QJsonObject &clip, double takeDuration);

// Splits a clip at `sourceTime` (seconds in the take). No-op if not strictly inside the clip.
QJsonArray split(const QJsonArray &clips, const QString &clipId, double sourceTime, double takeDuration);
QJsonArray trim(const QJsonArray &clips, const QString &clipId, double in, double out, double takeDuration);
QJsonArray move(const QJsonArray &clips, const QString &clipId, int newIndex);
QJsonArray remove(const QJsonArray &clips, const QString &clipId);
// Inserts after `afterId` (or appends when empty / not found).
QJsonArray insertAfter(const QJsonArray &clips, const QString &afterId, const QJsonObject &clip);

} // namespace Cut
} // namespace director

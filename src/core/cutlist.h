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

// A scene's cuts: the shots it is made of, in order. Each cut has its own description, length and
// takes, and the take chosen for it:
//   { "id": "cut-2", "title": "Badge", "description": "Close on the badge…", "params": { "duration": 4,
//     "firstFrame": "…", "lastFrame": "…" }, "selectedTake": "take-007" }
// Takes name their cut ("cut": "cut-2"); a take without one belongs to the first cut. A scene saved
// before cuts existed reads as one cut, "cut-1", holding all its takes, its selected take and its
// first/last frames. The scene's "selectedTake" is the take shown in the editor: the chosen take of
// the cut being worked on ("currentCut").
namespace SceneCuts {

QJsonArray list(const QJsonObject &scene); // never empty
int indexOf(const QJsonArray &cuts, const QString &cutId);
QJsonObject find(const QJsonObject &scene, const QString &cutId);
QString current(const QJsonObject &scene);
QString of(const QJsonObject &scene, const QJsonObject &take);
QString newId(const QJsonArray &cuts);
// The scene with its cuts written out (an older scene's frames move to its single cut).
QJsonObject materialize(const QJsonObject &scene);
// Makes `take` the chosen take of `cutId`, and the shown take when that cut is the current one.
QJsonObject choose(const QJsonObject &scene, const QString &cutId, const QString &take);
// Replaces cut `cutId` with `cut` (materializing first).
QJsonObject replace(const QJsonObject &scene, const QString &cutId, const QJsonObject &cut);

} // namespace SceneCuts
} // namespace director

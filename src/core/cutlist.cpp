// SPDX-License-Identifier: MIT
#include "cutlist.h"

#include <QUuid>

#include <algorithm>

namespace director::Cut {

namespace {
constexpr double kMinLength = 0.1; // seconds; shorter clips are not allowed

double resolvedOut(const QJsonObject &clip, double takeDuration)
{
    const double out = clip.value(QStringLiteral("out")).toDouble(-1);
    if (out < 0 || (takeDuration > 0 && out > takeDuration))
        return takeDuration > 0 ? takeDuration : std::max(out, 0.0);
    return out;
}
} // namespace

QString newId()
{
    return QUuid::createUuid().toString(QUuid::WithoutBraces).left(8);
}

QJsonObject makeClip(const QString &take, double in, double out)
{
    return {{QStringLiteral("id"), newId()},
            {QStringLiteral("take"), take},
            {QStringLiteral("in"), std::max(0.0, in)},
            {QStringLiteral("out"), out}};
}

bool isImplicit(const QJsonObject &scene)
{
    return scene.value(QStringLiteral("clips")).toArray().isEmpty();
}

QJsonArray effective(const QJsonObject &scene, const QJsonArray &takes)
{
    QJsonArray clips = scene.value(QStringLiteral("clips")).toArray();
    // Drop clips whose take no longer exists.
    for (int i = int(clips.size()) - 1; i >= 0; --i) {
        const QString take = clips[i].toObject().value(QStringLiteral("take")).toString();
        if (std::none_of(takes.begin(), takes.end(), [&](const QJsonValue &t) { return t.toObject().value(QStringLiteral("id")).toString() == take; }))
            clips.removeAt(i);
    }
    if (!clips.isEmpty() || !scene.value(QStringLiteral("clips")).toArray().isEmpty())
        return clips;
    // No explicit clips: the chosen take of each cut, in order.
    const QJsonArray cuts = SceneCuts::list(scene);
    QJsonArray out;
    for (const auto &cv : cuts) {
        const auto cut = cv.toObject();
        const QString selected = cut.value(QStringLiteral("selectedTake")).toString();
        for (const auto &tv : takes) {
            const auto t = tv.toObject();
            if (selected.isEmpty() || t.value(QStringLiteral("id")).toString() != selected)
                continue;
            QJsonObject c = makeClip(selected, t.value(QStringLiteral("in")).toDouble(0), t.value(QStringLiteral("out")).toDouble(-1));
            c.insert(QStringLiteral("id"), cuts.size() == 1 ? QStringLiteral("auto")
                                                             : QStringLiteral("auto-") + cut.value(QStringLiteral("id")).toString());
            out.append(c);
            break;
        }
    }
    return out;
}

int indexOf(const QJsonArray &clips, const QString &clipId)
{
    for (int i = 0; i < clips.size(); ++i)
        if (clips[i].toObject().value(QStringLiteral("id")).toString() == clipId)
            return i;
    return -1;
}

double length(const QJsonObject &clip, double takeDuration)
{
    return std::max(0.0, resolvedOut(clip, takeDuration) - clip.value(QStringLiteral("in")).toDouble());
}

QJsonArray split(const QJsonArray &clips, const QString &clipId, double sourceTime, double takeDuration)
{
    const int i = indexOf(clips, clipId);
    if (i < 0)
        return clips;
    const auto c = clips[i].toObject();
    const double in = c.value(QStringLiteral("in")).toDouble();
    const double out = resolvedOut(c, takeDuration);
    if (sourceTime <= in + kMinLength || sourceTime >= out - kMinLength)
        return clips;
    QJsonObject first = c;
    first.insert(QStringLiteral("out"), sourceTime);
    QJsonObject second = c;
    second.insert(QStringLiteral("id"), newId());
    second.insert(QStringLiteral("in"), sourceTime);
    QJsonArray result = clips;
    result[i] = first;
    result.insert(i + 1, second);
    return result;
}

QJsonArray trim(const QJsonArray &clips, const QString &clipId, double in, double out, double takeDuration)
{
    const int i = indexOf(clips, clipId);
    if (i < 0)
        return clips;
    const double maxOut = takeDuration > 0 ? takeDuration : std::max(out, in + kMinLength);
    in = std::clamp(in, 0.0, std::max(0.0, maxOut - kMinLength));
    out = (out < 0) ? maxOut : std::clamp(out, in + kMinLength, maxOut);
    auto c = clips[i].toObject();
    c.insert(QStringLiteral("in"), in);
    c.insert(QStringLiteral("out"), out);
    QJsonArray result = clips;
    result[i] = c;
    return result;
}

QJsonArray move(const QJsonArray &clips, const QString &clipId, int newIndex)
{
    const int i = indexOf(clips, clipId);
    if (i < 0)
        return clips;
    QJsonArray result = clips;
    const QJsonValue c = result.takeAt(i);
    newIndex = std::clamp(newIndex, 0, int(result.size()));
    result.insert(newIndex, c);
    return result;
}

QJsonArray remove(const QJsonArray &clips, const QString &clipId)
{
    const int i = indexOf(clips, clipId);
    if (i < 0)
        return clips;
    QJsonArray result = clips;
    result.removeAt(i);
    return result;
}

QJsonArray insertAfter(const QJsonArray &clips, const QString &afterId, const QJsonObject &clip)
{
    QJsonArray result = clips;
    const int i = afterId.isEmpty() ? -1 : indexOf(clips, afterId);
    if (i < 0)
        result.append(clip);
    else
        result.insert(i + 1, clip);
    return result;
}

} // namespace director::Cut

namespace director::SceneCuts {

namespace {
const QString kCuts = QStringLiteral("cuts");
const QString kId = QStringLiteral("id");
const QString kSelected = QStringLiteral("selectedTake");
} // namespace

QJsonArray list(const QJsonObject &scene)
{
    QJsonArray cuts = scene.value(kCuts).toArray();
    if (!cuts.isEmpty())
        return cuts;
    // A scene from before cuts: one cut with everything.
    const QJsonObject params = scene.value(QStringLiteral("params")).toObject();
    QJsonObject cutParams;
    for (const QString &k : {QStringLiteral("firstFrame"), QStringLiteral("lastFrame")})
        if (!params.value(k).toString().isEmpty())
            cutParams.insert(k, params.value(k));
    return {QJsonObject{{kId, QStringLiteral("cut-1")},
                        {QStringLiteral("title"), QString()},
                        {QStringLiteral("description"), QString()},
                        {QStringLiteral("params"), cutParams},
                        {kSelected, scene.value(kSelected).toString()}}};
}

int indexOf(const QJsonArray &cuts, const QString &cutId)
{
    for (int i = 0; i < cuts.size(); ++i)
        if (cuts[i].toObject().value(kId).toString() == cutId)
            return i;
    return -1;
}

QJsonObject find(const QJsonObject &scene, const QString &cutId)
{
    const QJsonArray cuts = list(scene);
    const int i = indexOf(cuts, cutId);
    return i < 0 ? QJsonObject() : cuts[i].toObject();
}

QString current(const QJsonObject &scene)
{
    const QJsonArray cuts = list(scene);
    const QString c = scene.value(QStringLiteral("currentCut")).toString();
    if (indexOf(cuts, c) >= 0)
        return c;
    // Otherwise the cut whose chosen take is shown, else the first.
    const QString shown = scene.value(kSelected).toString();
    for (const auto &cv : cuts)
        if (!shown.isEmpty() && cv.toObject().value(kSelected).toString() == shown)
            return cv.toObject().value(kId).toString();
    return cuts.first().toObject().value(kId).toString();
}

QString of(const QJsonObject &scene, const QJsonObject &take)
{
    const QJsonArray cuts = list(scene);
    const QString c = take.value(QStringLiteral("cut")).toString();
    return indexOf(cuts, c) >= 0 ? c : cuts.first().toObject().value(kId).toString();
}

QString newId(const QJsonArray &cuts)
{
    int n = 1;
    QString id;
    do
        id = QStringLiteral("cut-%1").arg(n++);
    while (indexOf(cuts, id) >= 0);
    return id;
}

QJsonObject materialize(const QJsonObject &scene)
{
    if (!scene.value(kCuts).toArray().isEmpty())
        return scene;
    QJsonObject s = scene;
    s.insert(kCuts, list(scene));
    QJsonObject params = s.value(QStringLiteral("params")).toObject();
    params.remove(QStringLiteral("firstFrame"));
    params.remove(QStringLiteral("lastFrame"));
    s.insert(QStringLiteral("params"), params);
    if (!s.contains(QStringLiteral("currentCut")))
        s.insert(QStringLiteral("currentCut"), list(scene).first().toObject().value(kId));
    return s;
}

QJsonObject choose(const QJsonObject &scene, const QString &cutId, const QString &take)
{
    QJsonObject s = materialize(scene);
    QJsonArray cuts = s.value(kCuts).toArray();
    const int i = indexOf(cuts, cutId);
    if (i < 0)
        return s;
    auto c = cuts[i].toObject();
    c.insert(kSelected, take);
    cuts[i] = c;
    s.insert(kCuts, cuts);
    if (current(s) == cutId)
        s.insert(kSelected, take);
    return s;
}

QJsonObject replace(const QJsonObject &scene, const QString &cutId, const QJsonObject &cut)
{
    QJsonObject s = materialize(scene);
    QJsonArray cuts = s.value(kCuts).toArray();
    const int i = indexOf(cuts, cutId);
    if (i < 0)
        return s;
    cuts[i] = cut;
    s.insert(kCuts, cuts);
    return s;
}

} // namespace director::SceneCuts

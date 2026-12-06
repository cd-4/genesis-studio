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
    const QString selected = scene.value(QStringLiteral("selectedTake")).toString();
    for (const auto &tv : takes) {
        const auto t = tv.toObject();
        if (t.value(QStringLiteral("id")).toString() != selected)
            continue;
        QJsonObject c = makeClip(selected, t.value(QStringLiteral("in")).toDouble(0), t.value(QStringLiteral("out")).toDouble(-1));
        c.insert(QStringLiteral("id"), QStringLiteral("auto"));
        return {c};
    }
    return {};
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

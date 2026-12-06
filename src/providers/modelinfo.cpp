// SPDX-License-Identifier: MIT
#include "modelinfo.h"

#include <QJsonArray>

namespace director {

QJsonObject ModelInfo::toJson() const
{
    QJsonArray d;
    for (int x : durations)
        d.append(x);
    return {{QStringLiteral("provider"), provider},
            {QStringLiteral("id"), id},
            {QStringLiteral("key"), key()},
            {QStringLiteral("name"), name.isEmpty() ? id : name},
            {QStringLiteral("caps"), QJsonArray::fromStringList(caps)},
            {QStringLiteral("maxRefImages"), maxRefImages},
            {QStringLiteral("acceptsRefVideo"), acceptsRefVideo},
            {QStringLiteral("aspectRatios"), QJsonArray::fromStringList(aspectRatios)},
            {QStringLiteral("durations"), d},
            {QStringLiteral("notes"), notes},
            {QStringLiteral("custom"), custom},
            {QStringLiteral("firstFrame"), firstFrame},
            {QStringLiteral("lastFrame"), lastFrame}};
}

ModelInfo ModelInfo::fromJson(const QJsonObject &o)
{
    ModelInfo m;
    m.provider = o.value(QStringLiteral("provider")).toString();
    m.id = o.value(QStringLiteral("id")).toString();
    m.name = o.value(QStringLiteral("name")).toString();
    for (const auto &c : o.value(QStringLiteral("caps")).toArray())
        m.caps << c.toString();
    m.maxRefImages = o.value(QStringLiteral("maxRefImages")).toInt();
    m.acceptsRefVideo = o.value(QStringLiteral("acceptsRefVideo")).toBool();
    for (const auto &a : o.value(QStringLiteral("aspectRatios")).toArray())
        m.aspectRatios << a.toString();
    for (const auto &d : o.value(QStringLiteral("durations")).toArray())
        m.durations << d.toInt();
    m.notes = o.value(QStringLiteral("notes")).toString();
    m.custom = o.value(QStringLiteral("custom")).toBool();
    m.firstFrame = o.value(QStringLiteral("firstFrame")).toBool();
    m.lastFrame = o.value(QStringLiteral("lastFrame")).toBool();
    return m;
}

} // namespace director

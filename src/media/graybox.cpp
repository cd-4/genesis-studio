// SPDX-License-Identifier: MIT
#include "graybox.h"

#include <QPainter>
#include <QPainterPath>

#include <algorithm>
#include <cmath>

namespace director {

namespace {
QRectF lerp(const QRectF &a, const QRectF &b, double f)
{
    return {a.x() + (b.x() - a.x()) * f, a.y() + (b.y() - a.y()) * f,
            a.width() + (b.width() - a.width()) * f, a.height() + (b.height() - a.height()) * f};
}

QRectF toPixels(const QRectF &n, const QSize &size)
{
    return {n.x() * size.width(), n.y() * size.height(), n.width() * size.width(),
            n.height() * size.height()};
}
} // namespace

QRectF GrayTrack::boxAt(double t) const
{
    if (keys.isEmpty())
        return {};
    if (t <= keys.first().t)
        return keys.first().box;
    if (t >= keys.last().t)
        return keys.last().box;
    for (int i = 1; i < keys.size(); ++i) {
        const auto &a = keys[i - 1];
        const auto &b = keys[i];
        if (t <= b.t) {
            const double span = b.t - a.t;
            return span <= 0 ? b.box : lerp(a.box, b.box, (t - a.t) / span);
        }
    }
    return keys.last().box;
}

QJsonObject GrayTrack::toJson() const
{
    QJsonArray k;
    for (const auto &key : keys)
        k.append(QJsonObject{{QStringLiteral("t"), key.t},
                             {QStringLiteral("x"), key.box.x()},
                             {QStringLiteral("y"), key.box.y()},
                             {QStringLiteral("w"), key.box.width()},
                             {QStringLiteral("h"), key.box.height()}});
    return {{QStringLiteral("id"), id},
            {QStringLiteral("mode"), mode},
            {QStringLiteral("shape"), shape},
            {QStringLiteral("start"), start},
            {QStringLiteral("end"), end},
            {QStringLiteral("keys"), k}};
}

GrayTrack GrayTrack::fromJson(const QJsonObject &o)
{
    GrayTrack t;
    t.id = o.value(QStringLiteral("id")).toString();
    t.mode = o.value(QStringLiteral("mode")).toString(QStringLiteral("cover"));
    t.shape = o.value(QStringLiteral("shape")).toString(QStringLiteral("rect"));
    t.start = o.value(QStringLiteral("start")).toDouble(0);
    t.end = o.value(QStringLiteral("end")).toDouble(-1);
    for (const auto &v : o.value(QStringLiteral("keys")).toArray()) {
        const auto k = v.toObject();
        t.keys.append({k.value(QStringLiteral("t")).toDouble(),
                       QRectF(k.value(QStringLiteral("x")).toDouble(), k.value(QStringLiteral("y")).toDouble(),
                              k.value(QStringLiteral("w")).toDouble(), k.value(QStringLiteral("h")).toDouble())});
    }
    std::sort(t.keys.begin(), t.keys.end(), [](const auto &a, const auto &b) { return a.t < b.t; });
    return t;
}

namespace Graybox {

QList<GrayTrack> tracksFromJson(const QJsonArray &arr)
{
    QList<GrayTrack> out;
    for (const auto &v : arr)
        out << GrayTrack::fromJson(v.toObject());
    return out;
}

QJsonArray tracksToJson(const QList<GrayTrack> &tracks)
{
    QJsonArray out;
    for (const auto &t : tracks)
        out.append(t.toJson());
    return out;
}

QImage renderMask(const QList<GrayTrack> &tracks, double t, const QSize &size)
{
    QImage img(size, QImage::Format_RGBA8888);
    img.fill(Qt::transparent);
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing, false);
    p.setPen(Qt::NoPen);
    p.setBrush(gray());

    QPainterPath reveal;
    bool anyReveal = false;
    for (const auto &track : tracks) {
        if (track.mode != QLatin1String("reveal") || !track.activeAt(t))
            continue;
        anyReveal = true;
        const QRectF r = toPixels(track.boxAt(t), size);
        if (track.shape == QLatin1String("ellipse"))
            reveal.addEllipse(r);
        else
            reveal.addRect(r);
    }
    if (anyReveal) {
        QPainterPath full;
        full.addRect(QRectF(QPointF(0, 0), QSizeF(size)));
        reveal.setFillRule(Qt::WindingFill);
        p.drawPath(full.subtracted(reveal.simplified()));
    }
    for (const auto &track : tracks) {
        if (track.mode == QLatin1String("reveal") || !track.activeAt(t))
            continue;
        const QRectF r = toPixels(track.boxAt(t), size);
        if (track.shape == QLatin1String("ellipse"))
            p.drawEllipse(r);
        else
            p.drawRect(r);
    }
    p.end();
    return img;
}

QJsonArray boxesAt(const QList<GrayTrack> &tracks, double t)
{
    QJsonArray out;
    for (const auto &track : tracks) {
        if (!track.activeAt(t))
            continue;
        const QRectF b = track.boxAt(t);
        out.append(QJsonObject{{QStringLiteral("x"), b.x()},
                               {QStringLiteral("y"), b.y()},
                               {QStringLiteral("w"), b.width()},
                               {QStringLiteral("h"), b.height()},
                               {QStringLiteral("mode"), track.mode},
                               {QStringLiteral("shape"), track.shape},
                               {QStringLiteral("trackId"), track.id}});
    }
    return out;
}

void setKey(GrayTrack &track, double t, const QRectF &box)
{
    const QRectF clamped(std::clamp(box.x(), -0.5, 1.0), std::clamp(box.y(), -0.5, 1.0),
                         std::clamp(box.width(), 0.005, 1.5), std::clamp(box.height(), 0.005, 1.5));
    for (auto &k : track.keys) {
        if (std::abs(k.t - t) < 0.01) {
            k.box = clamped;
            return;
        }
    }
    track.keys.append({t, clamped});
    std::sort(track.keys.begin(), track.keys.end(), [](const auto &a, const auto &b) { return a.t < b.t; });
}

} // namespace Graybox
} // namespace director

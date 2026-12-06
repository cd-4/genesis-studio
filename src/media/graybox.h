// SPDX-License-Identifier: MIT
#pragma once

#include <QColor>
#include <QImage>
#include <QJsonArray>
#include <QJsonObject>
#include <QPainterPath>
#include <QPointF>
#include <QList>
#include <QRectF>
#include <QString>

namespace director {

// Graybox tracks describe regions to regenerate in a video.
//   mode "cover":  the region is filled gray (regenerate what is inside)
//   mode "reveal": everything EXCEPT the region is filled gray (keep only what is inside)
// Geometry is normalized (0..1 of the frame) so it is resolution independent. Keyframes are
// interpolated linearly; before the first / after the last keyframe the box holds still.
// A track is visible between `start` and `end` seconds (end < 0 means until the end).
struct GrayKeyframe
{
    double t = 0;
    QRectF box; // normalized
};

// A painted stroke for "brush" tracks. Points are relative to the track's box (0..1), so a
// painted shape follows the box as it is keyframed: paint once, then track it over time.
struct GrayStroke
{
    double radius = 0.05; // fraction of the box width
    QList<QPointF> points;
};

struct GrayTrack
{
    QString id;
    QString mode = QStringLiteral("cover");
    QString shape = QStringLiteral("rect"); // "rect", "ellipse" or "brush"
    QList<GrayStroke> strokes;              // brush only
    double start = 0;
    double end = -1;
    QList<GrayKeyframe> keys; // sorted by t

    bool activeAt(double t) const { return !keys.isEmpty() && t >= start && (end < 0 || t <= end); }
    QRectF boxAt(double t) const;

    QJsonObject toJson() const;
    static GrayTrack fromJson(const QJsonObject &o);
};

namespace Graybox {

QList<GrayTrack> tracksFromJson(const QJsonArray &arr);
QJsonArray tracksToJson(const QList<GrayTrack> &tracks);

// The overlay for one frame: gray (#808080, opaque) where masked, transparent elsewhere.
QImage renderMask(const QList<GrayTrack> &tracks, double t, const QSize &size);

// For the live preview: [{x,y,w,h,mode,shape,trackId,strokes}] normalized boxes active at `t`.
QJsonArray boxesAt(const QList<GrayTrack> &tracks, double t);

// Adds or replaces the keyframe at time t (within 1/100 s) and keeps keys sorted.
void setKey(GrayTrack &track, double t, const QRectF &box);

// The filled area of a track at time t, in pixels.
QPainterPath shapeAt(const GrayTrack &track, double t, const QSize &size);

inline const QColor &gray()
{
    static const QColor c(0x80, 0x80, 0x80);
    return c;
}

} // namespace Graybox
} // namespace director

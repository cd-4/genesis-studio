// SPDX-License-Identifier: MIT
#pragma once

#include <QElapsedTimer>
#include <QList>
#include <QObject>
#include <QPointF>
#include <QPointer>

class QQuickItem;
class QQuickWindow;
class QWheelEvent;

namespace director {

// Makes scrolling feel direct in every window.
//
// Touchpads: Qt Quick's Flickable treats touchpad scroll events as a drag with a start
// threshold and velocity smoothing, and libinput (Linux) sends no momentum after the fingers
// lift, so scrolling feels sticky and stops dead. During a touchpad gesture this moves the
// scroll view under the pointer by exactly the distance the fingers moved (times the user's
// factor), hands the gesture to the enclosing view once an inner one hits its end, and when
// the fingers lift while moving, lets the view coast with Flickable's own flick.
//
// Mouse wheels keep Qt's handling, with their steps scaled by the factor.
class ScrollSpeed : public QObject
{
    Q_OBJECT
public:
    explicit ScrollSpeed(QObject *parent = nullptr);

    // Omarchy slows touchpads to 0.3x; 3x brings Qt Quick views back to about normal speed.
    static constexpr double DefaultFactor = 3.0;
    double factor() const { return m_factor; }
    void setFactor(double factor);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    struct Sample { qint64 time; QPointF delta; };

    bool touchpad(QQuickWindow *window, QWheelEvent *wheel);
    bool wheelScaled(QObject *watched, QWheelEvent *wheel);
    void coast(qint64 now);

    double m_factor = DefaultFactor;
    bool m_sending = false;
    QPointF m_remainder;             // sub-pixel wheel scroll carried to the next event
    QPointer<QQuickItem> m_target;   // the view the current gesture is scrolling
    QList<Sample> m_samples;         // recent movement of the target, for coasting
};

// Scrolls `flickable` (any Qt Quick Flickable) by `delta` pixels in the direction the content
// follows the fingers, clamped to its extents. Returns the distance actually moved.
QPointF scrollFlickable(QQuickItem *flickable, QPointF delta);
// The innermost interactive Flickable at `pos` (window coordinates) that can still move by
// `delta`, or with a null delta, the innermost one that can move at all.
QQuickItem *flickableAt(QQuickWindow *window, QPointF pos, QPointF delta);

} // namespace director

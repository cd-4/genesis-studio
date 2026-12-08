// SPDX-License-Identifier: MIT
#include "scrollspeed.h"

#include <QCoreApplication>
#include <QQuickItem>
#include <QQuickWindow>
#include <QWheelEvent>

#include <algorithm>
#include <cmath>

namespace director {

namespace {

struct Extent { qreal min, max, pos; };

Extent extent(const QQuickItem *f, bool vertical)
{
    const auto num = [f](const char *name) { return f->property(name).toReal(); };
    if (vertical) {
        const qreal min = num("originY") - num("topMargin");
        const qreal max = std::max(min, num("originY") + num("contentHeight") + num("bottomMargin") - f->height());
        return {min, max, num("contentY")};
    }
    const qreal min = num("originX") - num("leftMargin");
    const qreal max = std::max(min, num("originX") + num("contentWidth") + num("rightMargin") - f->width());
    return {min, max, num("contentX")};
}

bool isFlickable(const QQuickItem *item)
{
    return item->inherits("QQuickFlickable") && item->property("interactive").toBool();
}

// Can `f` move its content by -d along one axis (d > 0 means toward the start)?
bool canMove(const QQuickItem *f, qreal d, bool vertical)
{
    if (std::abs(d) < 0.01)
        return false;
    const Extent e = extent(f, vertical);
    return d > 0 ? e.pos > e.min + 0.5 : e.pos < e.max - 0.5;
}

// The topmost item at `scenePos`. Unlike QQuickItem::childAt it also looks inside unclipped
// items whose children spill outside their own bounds (zero-sized wrappers, for instance).
QQuickItem *deepestAt(QQuickItem *item, QPointF scenePos)
{
    QList<QQuickItem *> children = item->childItems();
    std::stable_sort(children.begin(), children.end(), [](QQuickItem *a, QQuickItem *b) { return a->z() < b->z(); });
    for (auto it = children.crbegin(); it != children.crend(); ++it) {
        QQuickItem *child = *it;
        if (!child->isVisible())
            continue;
        const bool inside = child->contains(child->mapFromScene(scenePos));
        if (!inside && child->clip())
            continue;
        if (QQuickItem *hit = deepestAt(child, scenePos))
            return hit;
        if (inside)
            return child;
    }
    return nullptr;
}

} // namespace

QPointF scrollFlickable(QQuickItem *f, QPointF delta)
{
    QPointF moved;
    for (const bool vertical : {true, false}) {
        const qreal d = vertical ? delta.y() : delta.x();
        if (!canMove(f, d, vertical))
            continue;
        const Extent e = extent(f, vertical);
        const qreal to = std::clamp(e.pos - d, e.min, e.max);
        f->setProperty(vertical ? "contentY" : "contentX", to);
        (vertical ? moved.ry() : moved.rx()) = e.pos - to;
    }
    return moved;
}

QQuickItem *flickableAt(QQuickWindow *window, QPointF pos, QPointF delta)
{
    for (QQuickItem *item = deepestAt(window->contentItem(), pos); item; item = item->parentItem()) {
        if (!isFlickable(item))
            continue;
        if (delta.isNull()) {
            if (extent(item, true).max > extent(item, true).min || extent(item, false).max > extent(item, false).min)
                return item;
        } else if (canMove(item, delta.y(), true) || canMove(item, delta.x(), false)) {
            return item;
        }
    }
    return nullptr;
}

ScrollSpeed::ScrollSpeed(QObject *parent)
    : QObject(parent)
{
}

void ScrollSpeed::setFactor(double factor)
{
    m_factor = std::clamp(factor, 0.25, 10.0);
    m_remainder = {};
}

bool ScrollSpeed::eventFilter(QObject *watched, QEvent *event)
{
    if (event->type() != QEvent::Wheel || m_sending || !watched->isWindowType())
        return false;
    auto *wheel = static_cast<QWheelEvent *>(event);
    auto *window = qobject_cast<QQuickWindow *>(watched);
    const bool isTouchpad = wheel->phase() != Qt::NoScrollPhase
        || (wheel->deviceType() == QInputDevice::DeviceType::TouchPad && !wheel->pixelDelta().isNull());
    // Modifier scrolls (zoom and the like) stay with whatever handles them.
    if (window && isTouchpad && wheel->modifiers() == Qt::NoModifier)
        return touchpad(window, wheel);
    return wheelScaled(watched, wheel);
}

bool ScrollSpeed::touchpad(QQuickWindow *window, QWheelEvent *wheel)
{
    const qint64 now = wheel->timestamp();
    switch (wheel->phase()) {
    case Qt::ScrollBegin:
        // Fingers on the pad stop any coasting, as on macOS.
        m_samples.clear();
        m_target = flickableAt(window, wheel->position(), {});
        if (m_target)
            QMetaObject::invokeMethod(m_target, "cancelFlick");
        return true;
    case Qt::ScrollEnd:
        coast(now);
        m_samples.clear();
        return true;
    case Qt::ScrollMomentum: // only macOS sends these; let Qt coast as usual there
        return false;
    default:
        break;
    }

    QPointF delta = QPointF(wheel->pixelDelta());
    if (delta.isNull())
        delta = QPointF(wheel->angleDelta()) / 8.0; // some drivers send only angles
    delta *= m_factor;
    if (delta.isNull())
        return true;

    // Keep scrolling the same view while it can still move; once it reaches its end, pass the
    // rest of the gesture to the view around it (a text box inside a page, for instance).
    QQuickItem *target = m_target;
    if (!target || !target->window() || (!canMove(target, delta.y(), true) && !canMove(target, delta.x(), false))) {
        QQuickItem *from = target && target->window() ? target->parentItem() : nullptr;
        target = nullptr;
        for (QQuickItem *item = from; item; item = item->parentItem())
            if (isFlickable(item) && (canMove(item, delta.y(), true) || canMove(item, delta.x(), false))) {
                target = item;
                break;
            }
        if (!target)
            target = flickableAt(window, wheel->position(), delta);
        if (target != m_target)
            m_samples.clear();
        m_target = target;
    }
    if (!target)
        return false; // nothing here scrolls: let Qt deliver it (sliders, custom handlers)

    const QPointF moved = scrollFlickable(target, delta);
    m_samples.append({now, moved});
    while (m_samples.size() > 1 && now - m_samples.first().time > 100)
        m_samples.removeFirst();
    return true;
}

void ScrollSpeed::coast(qint64 now)
{
    if (!m_target || m_samples.isEmpty())
        return;
    // Fingers that stopped before lifting mean "stay here".
    if (now - m_samples.last().time > 60)
        return;
    QPointF distance;
    for (const Sample &s : std::as_const(m_samples))
        distance += s.delta;
    const qreal span = std::max<qreal>(16, m_samples.last().time - m_samples.first().time);
    const QPointF velocity = distance * (1000.0 / span); // px/s, positive = toward the start
    if (std::hypot(velocity.x(), velocity.y()) < 150)
        return;
    QMetaObject::invokeMethod(m_target, "flick", Q_ARG(qreal, velocity.x()), Q_ARG(qreal, velocity.y()));
}

bool ScrollSpeed::wheelScaled(QObject *watched, QWheelEvent *wheel)
{
    if (std::abs(m_factor - 1.0) < 0.01)
        return false;
    QPoint pixels;
    if (!wheel->pixelDelta().isNull()) {
        const QPointF exact = QPointF(wheel->pixelDelta()) * m_factor + m_remainder;
        pixels = QPoint(int(std::trunc(exact.x())), int(std::trunc(exact.y())));
        m_remainder = exact - QPointF(pixels);
    }
    const QPoint angle = (QPointF(wheel->angleDelta()) * m_factor).toPoint();
    if (pixels.isNull() && angle.isNull() && wheel->phase() == Qt::ScrollUpdate)
        return true; // all carried over to the next event

    QWheelEvent scaled(wheel->position(), wheel->globalPosition(), pixels, angle, wheel->buttons(), wheel->modifiers(),
                       wheel->phase(), wheel->inverted(), wheel->source(), wheel->pointingDevice());
    scaled.setTimestamp(wheel->timestamp());
    m_sending = true;
    QCoreApplication::sendEvent(watched, &scaled);
    m_sending = false;
    wheel->setAccepted(scaled.isAccepted());
    return true;
}

} // namespace director

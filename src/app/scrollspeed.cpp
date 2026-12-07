// SPDX-License-Identifier: MIT
#include "scrollspeed.h"

#include <QCoreApplication>
#include <QWheelEvent>
#include <QWindow>

#include <cmath>

namespace director {

ScrollSpeed::ScrollSpeed(QObject *parent)
    : QObject(parent)
{
}

void ScrollSpeed::setFactor(double factor)
{
    m_factor = std::clamp(factor, 0.25, 6.0);
    m_remainder = {};
}

bool ScrollSpeed::eventFilter(QObject *watched, QEvent *event)
{
    if (event->type() != QEvent::Wheel || m_sending || !watched->isWindowType() || std::abs(m_factor - 1.0) < 0.01)
        return false;
    auto *wheel = static_cast<QWheelEvent *>(event);

    // Touchpads report pixels: scale them, keeping the fraction for the next event so slow
    // scrolls still move. Mouse wheels report angles in 1/8 degree steps: scale those too.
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
    event->setAccepted(scaled.isAccepted());
    return true;
}

} // namespace director

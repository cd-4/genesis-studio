// SPDX-License-Identifier: MIT
#pragma once

#include <QObject>
#include <QPointF>

namespace director {

// Scales mouse-wheel and touchpad scrolling in every window by a user-chosen factor.
// Qt Quick scrolls by exactly the pixels the system reports, which can feel slow on touchpads
// (Hyprland/Omarchy, for example, default to a 0.3× touchpad scroll factor).
class ScrollSpeed : public QObject
{
    Q_OBJECT
public:
    explicit ScrollSpeed(QObject *parent = nullptr);

    double factor() const { return m_factor; }
    void setFactor(double factor);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    double m_factor = 1.0;
    bool m_sending = false;
    QPointF m_remainder; // sub-pixel scroll carried to the next event
};

} // namespace director

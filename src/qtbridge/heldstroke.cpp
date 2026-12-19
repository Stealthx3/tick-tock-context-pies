// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "heldstroke.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QMouseEvent>

using namespace Qt::StringLiterals;

namespace ticktock::qtbridge
{

HeldStroke::HeldStroke(QObject *parent)
    : QObject(parent)
{
    m_next.setSingleShot(true);
    m_next.setInterval(8);
    connect(&m_next, &QTimer::timeout, this, [this] {
        send(false);
    });
}

void HeldStroke::note(QObject *watched, const QEvent *event)
{
    const QEvent::Type type = event->type();
    if (!watched->isWindowType() || (type != QEvent::MouseButtonPress && type != QEvent::MouseMove && type != QEvent::MouseButtonRelease)) {
        return;
    }
    const auto *mouse = static_cast<const QMouseEvent *>(event);
    const QPoint at = mouse->position().toPoint();
    if (type == QEvent::MouseButtonPress) {
        if (mouse->button() == Qt::RightButton) {
            m_window = static_cast<QWindow *>(watched);
            m_press = m_at = at;
            m_down = true;
            m_moved = false;
            m_path.clear();
            m_next.stop();
        }
        return;
    }
    if (!m_down || watched != m_window) {
        return;
    }
    m_at = at;
    m_moved = m_moved || (at - m_press).manhattanLength() >= strokeFrom;
    if (type == QEvent::MouseMove) {
        if (!m_path.isEmpty() && m_moved && !m_next.isActive()) {
            m_next.start();
        }
    } else if (mouse->button() == Qt::RightButton) {
        m_down = false;
        m_next.stop();
        if (!m_path.isEmpty()) {
            send(true);
            m_path.clear();
        }
    }
}

std::optional<QPoint> HeldStroke::pressedAt() const
{
    return m_down && m_window ? std::optional<QPoint>(m_press) : std::nullopt;
}

void HeldStroke::follow(const QString &path)
{
    if (m_down) {
        m_path = path;
        if (m_moved) {
            m_next.start(); // on its way already
        }
    }
}

void HeldStroke::send(bool released)
{
    QDBusMessage call = QDBusMessage::createMethodCall(u"org.ticktock.ContextPies"_s, u"/ContextPies"_s, u"org.ticktock.ContextPies"_s, u"Stroke"_s);
    call << m_path << m_at.x() << m_at.y() << m_moved << released;
    call.setAutoStartService(false);
    QDBusConnection::sessionBus().send(call);
}

} // namespace ticktock::qtbridge

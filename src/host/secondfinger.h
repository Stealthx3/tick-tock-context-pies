// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// A finger held on another program's window (an app icon or a file on the
// Table) opens a pie and goes on through it: that window keeps the touch and
// tells the host what it does (ExpectStroke, docs/dbus-api.md). A touch that
// begins on the pie's own surface meanwhile is a second finger: it ends the
// stroke, and is kept from the pie until it lifts, so neither finger chooses.

#pragma once

#include <QEvent>
#include <QObject>
#include <QWindow>

#include <functional>
#include <utility>

/// Filters the touches of `pie`, and goes with it.
class SecondFinger : public QObject
{
public:
    /// `endStroke`: ends the stroke through `pie`; false when none goes on.
    SecondFinger(QWindow *pie, std::function<bool()> endStroke)
        : QObject(pie)
        , m_endStroke(std::move(endStroke))
    {
        pie->installEventFilter(this);
    }

protected:
    bool eventFilter(QObject *, QEvent *event) override
    {
        switch (event->type()) {
        case QEvent::TouchBegin:
            m_kept = m_endStroke();
            break;
        case QEvent::TouchUpdate:
        case QEvent::TouchEnd:
        case QEvent::TouchCancel:
            break;
        default:
            return false;
        }
        const bool kept = m_kept;
        if (event->type() == QEvent::TouchEnd || event->type() == QEvent::TouchCancel) {
            m_kept = false;
        }
        if (kept) {
            event->accept(); // or Qt makes a mouse click of it
        }
        return kept;
    }

private:
    std::function<bool()> m_endStroke;
    bool m_kept = false;
};

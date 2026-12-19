// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// One stroke through a context pie (rule 2.17: "press, drag and release
// selects in one stroke"; the maintainer, 2026-12-18). The right-press that
// asks for the menu belongs to the app: until it is let go, the compositor
// sends every move and the release to the app's window, not to the pie above
// it. So the bridge passes them on to the host, which gives them to the pie
// as the moves and the release of the press that summoned it.

#pragma once

#include <QObject>
#include <QPoint>
#include <QPointer>
#include <QString>
#include <QTimer>
#include <QWindow>

#include <optional>

namespace ticktock::qtbridge
{

class HeldStroke : public QObject
{
    Q_OBJECT

public:
    explicit HeldStroke(QObject *parent = nullptr);

    /// Every event of the app's windows, from the bridge's event filter. It
    /// takes none of them: the app sees its own release.
    void note(QObject *watched, const QEvent *event);
    /// The right button is down: where in its window it was pressed.
    std::optional<QPoint> pressedAt() const;
    /// The menu asked for by this press is open as a pie, exported at `path`:
    /// what the pointer does from now on goes to the host with it.
    void follow(const QString &path);

    /// How far the pointer goes before it is a stroke and not the shake of a
    /// click, in px. A ring moved off a screen's edge can have a slice right
    /// under the press. PLACEHOLDER.
    static constexpr int strokeFrom = 24;

private:
    void send(bool released);

    QPointer<QWindow> m_window;
    QPoint m_press;
    QPoint m_at;
    bool m_down = false;
    bool m_moved = false;
    QString m_path;
    QTimer m_next; ///< Moves go out at most once per interval.
};

} // namespace ticktock::qtbridge

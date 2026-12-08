// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The Qt bridge's own D-Bus service in each app it runs in, for the Context
// slice (rule 1.5): org.ticktock.QtBridge.pid<process id>, object /QtBridge,
// interface org.ticktock.QtBridge. The context pie host calls it from
// ShowContextAt (docs/dbus-api.md).

#pragma once

#include <QObject>
#include <QString>

namespace ticktock::qtbridge
{

class ContextService : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.ticktock.QtBridge")

public:
    explicit ContextService(QObject *parent = nullptr);
    /// Takes the bus name and object once the app's event loop runs.
    void registerLater();

public Q_SLOTS:
    /// Asks this app for its context menu at (x, y) in the client area of
    /// its window titled `caption` (else its focused window), or, with
    /// `input` "keyboard", for the focused item's: a context menu event is
    /// posted to that window, as Qt sends one for a right-click or the Menu
    /// key. The menu then goes to the host through the bridge as any other.
    /// No synthetic input. False when the app has no such window.
    bool ShowContextMenu(const QString &caption, int x, int y, const QString &input);
    /// Exports the menu bar of this app's window titled `caption` (else its
    /// active or first main window) over DBusMenu, for the menu-bar pie:
    /// the app keeps the bar in its window (the ticktock theme gives Qt no
    /// platform menu bar; maintainer decision on live walk LW-72). Returns
    /// the object path on this connection, or "" when there is no bar. The
    /// export goes away once the host chose or closed it, or after a minute.
    QString ExportMenuBar(const QString &caption);

private:
    int m_menuBars = 0;
};

} // namespace ticktock::qtbridge

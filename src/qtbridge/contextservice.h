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
    /// For the window pie's Menu bar item: whether the window titled
    /// `caption` (else the app's active or first main window) has a menu bar
    /// in it (QMenuBar with menus), and whether it shows. 1 shown, 0 hidden,
    /// -1 no menu bar.
    int MenuBarState(const QString &caption);
    /// Shows or hides that window's menu bar. When the window has the app's
    /// own "Show Menubar" action (KStandardAction::ShowMenubar, object name
    /// "options_show_menubar"), it is triggered, so the app remembers the
    /// choice and its own check stays right; otherwise the bar itself is
    /// shown or hidden. Runs just after the reply, since an app may ask
    /// something first (KWrite warns before it hides its bar). False when
    /// the window has no menu bar.
    bool SetMenuBarShown(const QString &caption, bool shown);

private:
    int m_menuBars = 0;
};

} // namespace ticktock::qtbridge

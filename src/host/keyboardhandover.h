// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// What a pie's choice may do only once the app has the keyboard back from
// the pie: Paste and the like in a Qt app (the clipboard is offered to the
// focused app only, src/qtbridge/keyboardback.h), and the on-screen keyboard
// (KWin shows it for the focused window only, onscreenkeyboard.h).
//
// When that is: KWin (6.6 to 6.8) leaves the keyboard on the pie's surface
// until the surface is gone. Setting its keyboard interactivity to none as
// the pie closes changes nothing while it is still mapped
// (LayerShellV1Window::handleAcceptsFocusChanged() only ever activates), and
// it stays mapped for the look's close motion: 0.4 s at the standard
// animation speed, up to 2 s at a slower one (the pie engine's maxCloseMs).
// So nothing here counts time from the choice. The host says when it has
// taken the surface away, and KWin is asked to answer (wl_display.sync) on
// the same connection: once it does, it has handled the unmap, and with it
// moved the keyboard on. A KWin that takes the keyboard from a surface that
// gives it up (interactivity none) says so with wl_keyboard.leave, and the
// wait ends there, before the close motion does.

#pragma once

#include <QObject>

#include <functional>
#include <vector>

namespace ticktock::contextpies
{

class KeyboardHandover : public QObject
{
    Q_OBJECT

public:
    explicit KeyboardHandover(QObject *parent = nullptr);

    /// Runs `run`, once, when the keyboard has left the open pie. Call it
    /// while the pie's surface is up; surfaceGone() must follow.
    void then(std::function<void()> run);
    /// The pie's surface was just hidden: its unmap is on its way to KWin.
    void surfaceGone();

private:
    /// Runs what waits, once KWin has handled all this program sent it.
    void runOnceCompositorCaughtUp();

    std::vector<std::function<void()>> m_waiting;
};

} // namespace ticktock::contextpies

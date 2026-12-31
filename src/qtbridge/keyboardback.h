// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// When a choice made in a pie runs in the app (the Qt bridge, menubridge.h
// and platformmenu.h): once the app has the keyboard back.
//
// On Wayland a client is offered the clipboard (wl_data_device's selection)
// only while it has the keyboard focus, and while the pie is open its
// surface has the keyboard. Run then, Paste found the clipboard empty
// (Konsole's terminal, 2026-12-31): the app had no offer, so it read nothing,
// although the same paste from its toolbar worked. KWin gives the keyboard
// back to the app's window once the closing pie's surface is gone, and only
// then the host sends the choice, a DBusMenu "clicked" event
// (src/host/keyboardhandover.h). It comes over D-Bus and the keyboard over
// the Wayland socket, so the app may read the choice first: it waits here.

#pragma once

#include <functional>

class QObject;

namespace ticktock::qtbridge
{

/// The longest a choice waits for the app's keyboard: should another window
/// take it (a window that opened meanwhile, a click elsewhere), or the menu's
/// window never take it (a panel), the choice still runs, without the
/// clipboard if it needed it. It only has to cover how far the app is behind
/// in reading its Wayland socket, not the pie's closing: KWin has moved the
/// keyboard before the choice is sent. On one processor core shared with
/// three busy loops, all 98 choices measured found the app with the keyboard
/// already (docs/status/2026-12-31-keyboard-handover.md).
inline constexpr int keyboardBackTimeoutMs = 500;

/// Runs `run` once a window of this app has the keyboard focus
/// (QGuiApplication::focusWindow()): at once if one has it now, else when
/// one gets it, or after `timeoutMs` without it (of the app's own running
/// time: time it was stalled does not count). Never runs once `context` is
/// gone.
void afterKeyboardBack(QObject *context, std::function<void()> run, int timeoutMs = keyboardBackTimeoutMs);

} // namespace ticktock::qtbridge

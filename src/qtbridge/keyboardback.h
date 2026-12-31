// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// When a choice made in a pie runs in the app (the Qt bridge, menubridge.h
// and platformmenu.h): once the app has the keyboard back.
//
// On Wayland a client is offered the clipboard (wl_data_device's selection)
// only while it has the keyboard focus, and while the pie is open its
// surface has the keyboard. A choice comes as a DBusMenu "clicked" event
// while the pie is still up; run at once, Paste found the clipboard empty
// (Konsole's terminal, 2026-12-31): the app had no offer, so it read nothing,
// although the same paste from its toolbar worked. The pie gives the keyboard
// back as it closes on the choice, and KWin hands it to the app's window
// again; the choice runs then.

#pragma once

#include <functional>

class QObject;

namespace ticktock::qtbridge
{

/// The longest a choice waits for the app's keyboard: should another window
/// take it (a window that opened meanwhile, a click elsewhere), the choice
/// still runs, without the clipboard if it needed it.
inline constexpr int keyboardBackTimeoutMs = 500;

/// Runs `run` once a window of this app has the keyboard focus
/// (QGuiApplication::focusWindow()): at once if one has it now, else when
/// one gets it, or after `timeoutMs` without it. Never runs once `context`
/// is gone.
void afterKeyboardBack(QObject *context, std::function<void()> run, int timeoutMs = keyboardBackTimeoutMs);

} // namespace ticktock::qtbridge

// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The on-screen keyboard for the text pie's Show keyboard item (textpie.h,
// the on-screen keyboard work the maintainer approved on 2026-12-31): KWin's
// /VirtualKeyboard (org.kde.kwin.VirtualKeyboard), the interface Plasma's
// On-Screen Keyboard applet, its lock screen button and the Timepiece's
// keyboard pie turn.
//
// KWin shows its keyboard by itself only after touch or pen input (or
// always, when started with KWIN_IM_SHOW_ALWAYS=1), so the item calls
// forceActivate(), as the lock screen's button does: the keyboard then comes
// up for the focused field whatever the last input was, also with a
// hardware keyboard connected. KWin ties a request to show to the window
// that has the keyboard at that moment and drops it when the keyboard moves
// on (InputMethod::setTrackedWindow()); while the pie is open its surface
// has the keyboard. So the item shows it once the pie has given the keyboard
// back to the app (afterKeyboardLeft()), as the Qt bridge runs Paste only
// then (src/qtbridge/keyboardback.h).
//
// What forceActivate() does differs by KWin version:
// - 6.6 runs the keyboard only while `enabled` is on, and tick-tock-input's
//   watcher turns it off while a hardware keyboard is connected: the item
//   turns it on first, and off again once the keyboard is hidden. `available`
//   does not follow `enabled`, so the item stays offered. The panel then
//   comes up only where KWin would show it by itself (shouldShowOnActive():
//   the last input was touch or pen, or KWin was started with
//   KWIN_IM_SHOW_ALWAYS=1, as the Tick-Tock session starts it).
// - 6.7 has `mode` instead and the same limit (mode 2, any input, passes
//   it): the item sets mode 2 while the keyboard is up and puts the mode
//   back once it is hidden.
// - 6.8 shows the panel on forceActivate() whatever the mode (KWin commit
//   ebb2ab8d02, for the lock and login screens).
// A setting the item changed is put back after 10 s if the keyboard never
// came up.

#pragma once

#include <QDBusConnection>
#include <QObject>
#include <QString>
#include <QVariant>

#include <functional>

class QTimer;

namespace ticktock::contextpies
{

/// The longest the item waits for the pie to give the keyboard back: should
/// it keep it (a surface that never had it), the keyboard still comes up.
inline constexpr int keyboardLeftTimeoutMs = 500;

/// Runs `run` once no window of this program has the keyboard focus
/// (QGuiApplication::focusWindow() is none): at once if none has it now,
/// else when the last one loses it, or after `timeoutMs`. Never runs once
/// `context` is gone.
void afterKeyboardLeft(QObject *context, std::function<void()> run, int timeoutMs = keyboardLeftTimeoutMs);

class OnScreenKeyboard : public QObject
{
    Q_OBJECT

public:
    /// `service`: KWin's D-Bus name (a stand-in's in the end-to-end tests).
    explicit OnScreenKeyboard(const QDBusConnection &bus = QDBusConnection::sessionBus(), const QString &service = QStringLiteral("org.kde.KWin"),
                              QObject *parent = nullptr);

    /// KWin has an on-screen keyboard set up (`available`).
    bool available() const
    {
        return m_available;
    }
    /// It is up now (`visible`).
    bool visible() const
    {
        return m_visible;
    }

    /// Shows it for the focused field: first turns `enabled` on (6.6) or sets
    /// `mode` to 2 (6.7 and later) where needed, put back once it is hidden;
    /// then forceActivate().
    void show();
    /// Hides it (`active` off).
    void hide();

Q_SIGNALS:
    void changed();

private Q_SLOTS:
    void read();

private:
    void set(const QString &name, const QVariant &value);
    void turnBackOff();

    QDBusConnection m_bus;
    QString m_service;
    bool m_available = false;
    bool m_visible = false;
    bool m_enabled = true;
    bool m_hasMode = false; ///< KWin 6.7 or later: `mode`, and `enabled` only read.
    int m_mode = 1; ///< KWin 6.7's VirtualKeyboardVisibility: 0 never, 1 touch and pen, 2 any input.
    bool m_turnedOn = false; ///< show() changed `enabled` or `mode`: put back once hidden.
    QString m_restoreName;
    QVariant m_restoreValue;
    bool m_shownSinceOn = false;
    QTimer *m_neverShown = nullptr;
    int m_generation = 0;
};

} // namespace ticktock::contextpies

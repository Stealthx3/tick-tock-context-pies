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
// KWin 6.6 runs the keyboard only while `enabled` is on, and tick-tock-input's
// watcher turns it off while a hardware keyboard is connected; there the
// item turns it on, and off again once the keyboard is hidden. KWin 6.7 and
// later (with `mode`) always run it: forceActivate() is enough.

#pragma once

#include <QDBusConnection>
#include <QObject>
#include <QString>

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

    /// Shows it for the focused field: turns it on first where KWin runs it
    /// only while on (6.6), then forceActivate().
    void show();
    /// Hides it (`active` off).
    void hide();

Q_SIGNALS:
    void changed();

private Q_SLOTS:
    void read();

private:
    void set(const QString &name, bool value);
    void turnBackOff();

    QDBusConnection m_bus;
    QString m_service;
    bool m_available = false;
    bool m_visible = false;
    bool m_enabled = true;
    bool m_hasMode = false; ///< KWin 6.7 or later: `mode`, and `enabled` only read.
    bool m_turnedOn = false; ///< show() turned `enabled` on: off again once hidden.
    bool m_shownSinceOn = false;
    QTimer *m_neverShown = nullptr;
    int m_generation = 0;
};

} // namespace ticktock::contextpies

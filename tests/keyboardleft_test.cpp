// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The text pie's Show keyboard asks KWin for the on-screen keyboard once the
// pie has given the keyboard back (src/host/onscreenkeyboard.h): KWin ties
// the request to the window with the keyboard focus, and drops it when the
// focus moves on, so asked while the pie had it, the keyboard never came up
// for the app's field.

#include "onscreenkeyboard.h"

#include "check.h"

#include <QElapsedTimer>
#include <QGuiApplication>
#include <QObject>
#include <QWindow>
#include <qpa/qwindowsysteminterface.h>

using namespace ticktock::contextpies;

namespace
{
/// Runs the event loop until `done` or `ms` have passed.
template<typename F>
void spin(int ms, F done)
{
    QElapsedTimer t;
    t.start();
    while (!done() && t.elapsed() < ms) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
    }
}

/// The pie's surface has the keyboard, or lets it go (to the app's window),
/// as the platform plugin reports it from the compositor.
void focus(QWindow &surface)
{
    QWindowSystemInterface::handleFocusWindowChanged(&surface, Qt::ActiveWindowFocusReason);
    QWindowSystemInterface::flushWindowSystemEvents();
}

void letGo()
{
    QWindowSystemInterface::handleFocusWindowChanged(nullptr, Qt::ActiveWindowFocusReason);
    QWindowSystemInterface::flushWindowSystemEvents();
}

/// While the pie has the keyboard, the keyboard waits; it is asked for as
/// the pie lets go, not before, and once.
void waitsForThePieToLetGo(QWindow &surface)
{
    focus(surface);
    CHECK(QGuiApplication::focusWindow() == &surface);
    QObject context;
    int ran = 0;
    bool pieHadItThen = true;
    afterKeyboardLeft(&context, [&] {
        ++ran;
        pieHadItThen = QGuiApplication::focusWindow() != nullptr;
    }, 5000);
    spin(200, [&] {
        return ran > 0;
    });
    CHECK(ran == 0);
    letGo();
    spin(1000, [&] {
        return ran > 0;
    });
    CHECK(ran == 1);
    CHECK(!pieHadItThen);
    // Once: neither a later focus change nor the timeout runs it again.
    focus(surface);
    letGo();
    spin(100, [] {
        return false;
    });
    CHECK(ran == 1);
}

/// The pie has no keyboard (another window has it): at once.
void runsAtOnceWithoutTheKeyboard()
{
    letGo();
    CHECK(QGuiApplication::focusWindow() == nullptr);
    QObject context;
    int ran = 0;
    afterKeyboardLeft(&context, [&] {
        ++ran;
    });
    CHECK(ran == 1);
}

/// The pie keeps the keyboard: the keyboard is still asked for, after the
/// timeout.
void runsAfterTheTimeout(QWindow &surface)
{
    focus(surface);
    QObject context;
    int ran = 0;
    QElapsedTimer t;
    t.start();
    afterKeyboardLeft(&context, [&] {
        ++ran;
    }, 150);
    spin(2000, [&] {
        return ran > 0;
    });
    CHECK(ran == 1);
    CHECK(t.elapsed() >= 140);
}

/// Its owner is gone meanwhile: nothing runs.
void neverAfterTheContextIsGone(QWindow &surface)
{
    focus(surface);
    int ran = 0;
    {
        QObject context;
        afterKeyboardLeft(&context, [&] {
            ++ran;
        }, 100);
    }
    letGo();
    spin(300, [] {
        return false;
    });
    CHECK(ran == 0);
}
} // namespace

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    QWindow surface;
    surface.resize(200, 100);
    surface.show();
    waitsForThePieToLetGo(surface);
    runsAtOnceWithoutTheKeyboard();
    runsAfterTheTimeout(surface);
    neverAfterTheContextIsGone(surface);
    return failures ? 1 : 0;
}

// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// A choice from a pie runs in the app once it has the keyboard back
// (src/qtbridge/keyboardback.h): on Wayland the clipboard is offered to the
// focused app only, and Paste run before that found it empty.

#include "keyboardback.h"

#include "check.h"

#include <QElapsedTimer>
#include <QGuiApplication>
#include <QObject>
#include <QThread>
#include <QWindow>
#include <qpa/qwindowsysteminterface.h>

using namespace ticktock::qtbridge;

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

/// The keyboard leaves the app (the pie's surface takes it) or comes back
/// to its window, as the platform plugin reports it from the compositor.
void unfocus(QWindow &)
{
    QWindowSystemInterface::handleFocusWindowChanged(nullptr, Qt::ActiveWindowFocusReason);
    QWindowSystemInterface::flushWindowSystemEvents();
}

void focus(QWindow &window)
{
    QWindowSystemInterface::handleFocusWindowChanged(&window, Qt::ActiveWindowFocusReason);
    QWindowSystemInterface::flushWindowSystemEvents();
}

/// With no window focused (the pie has the keyboard), the choice waits, and
/// runs as a window of the app gets the keyboard, not before.
void waitsForTheKeyboard(QWindow &window)
{
    unfocus(window);
    CHECK(QGuiApplication::focusWindow() == nullptr);
    QObject context;
    int ran = 0;
    bool focusedThen = false;
    afterKeyboardBack(&context, [&] {
        ++ran;
        focusedThen = QGuiApplication::focusWindow() != nullptr;
    }, 5000);
    spin(200, [&] {
        return ran > 0;
    });
    CHECK(ran == 0);
    focus(window);
    spin(1000, [&] {
        return ran > 0;
    });
    CHECK(ran == 1);
    CHECK(focusedThen);
    // Once: neither a later focus change nor the timeout runs it again.
    unfocus(window);
    focus(window);
    spin(100, [] {
        return false;
    });
    CHECK(ran == 1);
}

/// A window of the app has the keyboard already: at once.
void runsAtOnceWithTheKeyboard(QWindow &window)
{
    focus(window);
    CHECK(QGuiApplication::focusWindow() == &window);
    QObject context;
    int ran = 0;
    afterKeyboardBack(&context, [&] {
        ++ran;
    });
    CHECK(ran == 1);
}

/// The keyboard never comes back (another app's window took it): the choice
/// still runs, after the timeout.
void runsAfterTheTimeout(QWindow &window)
{
    unfocus(window);
    QObject context;
    int ran = 0;
    QElapsedTimer t;
    t.start();
    afterKeyboardBack(&context, [&] {
        ++ran;
    }, 150);
    spin(2000, [&] {
        return ran > 0;
    });
    CHECK(ran == 1);
    CHECK(t.elapsed() >= 140);
}

/// The app was busy for longer than the timeout, and the keyboard came back
/// meanwhile: the timeout is due by the clock, but the choice still waits for
/// the app to read that it has the keyboard, and runs with it.
void aStalledAppReadsItsKeyboardFirst(QWindow &window)
{
    unfocus(window);
    QObject context;
    int ran = 0;
    bool focusedThen = false;
    afterKeyboardBack(&context, [&] {
        ++ran;
        focusedThen = QGuiApplication::focusWindow() != nullptr;
    }, 500);
    QThread::msleep(700);
    for (int i = 0; i < 3; ++i) { // the due timer runs before the news is read
        QCoreApplication::processEvents();
    }
    CHECK(ran == 0);
    focus(window);
    spin(1000, [&] {
        return ran > 0;
    });
    CHECK(ran == 1);
    CHECK(focusedThen);
}

/// The menu the choice was for is gone meanwhile: nothing runs.
void neverAfterTheContextIsGone(QWindow &window)
{
    unfocus(window);
    int ran = 0;
    {
        QObject context;
        afterKeyboardBack(&context, [&] {
            ++ran;
        }, 100);
    }
    focus(window);
    spin(300, [] {
        return false;
    });
    CHECK(ran == 0);
}
} // namespace

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    QWindow window;
    window.resize(200, 100);
    window.show();
    waitsForTheKeyboard(window);
    runsAtOnceWithTheKeyboard(window);
    runsAfterTheTimeout(window);
    aStalledAppReadsItsKeyboardFirst(window);
    neverAfterTheContextIsGone(window);
    return failures ? 1 : 0;
}

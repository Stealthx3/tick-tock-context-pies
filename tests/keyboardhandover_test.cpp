// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// What needs the app to have the keyboard back (a Qt app's Paste, the
// on-screen keyboard) runs once the pie's surface is gone, however long the
// close motion takes (src/host/keyboardhandover.h): the keyboard is the
// pie's until then, and a fixed wait ran out before it at a slow animation
// speed or on a busy computer. Offscreen: the part with KWin (wl_display.sync)
// is the end-to-end tests' (paste, keyboard).

#include "keyboardhandover.h"

#include "check.h"

#include <QElapsedTimer>
#include <QGuiApplication>
#include <QWindow>
#include <qpa/qwindowsysteminterface.h>

#include <memory>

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

void spin(int ms)
{
    spin(ms, [] {
        return false;
    });
}

/// The pie's surface has the keyboard, or KWin takes it, as the platform
/// plugin reports it from the compositor.
void focus(QWindow *surface)
{
    QWindowSystemInterface::handleFocusWindowChanged(surface, Qt::ActiveWindowFocusReason);
    QWindowSystemInterface::flushWindowSystemEvents();
}

/// Nothing runs while the surface is up, longer than any wait there was
/// (500 ms); what waits runs once it is gone, in order, and once.
void waitsForTheSurfaceToGo(QWindow &surface)
{
    focus(&surface);
    KeyboardHandover handover;
    QString ran;
    handover.then([&] {
        ran += u'a';
    });
    handover.then([&] {
        ran += u'b';
    });
    spin(1200);
    CHECK(ran.isEmpty());
    handover.surfaceGone();
    CHECK(ran.isEmpty()); // not from inside the call: KWin has not seen it yet
    spin(1000, [&] {
        return !ran.isEmpty();
    });
    CHECK(ran == u"ab");
    focus(nullptr);
    handover.surfaceGone();
    spin(100);
    CHECK(ran == u"ab");
}

/// A compositor that takes the keyboard from the closing pie at once: no
/// wait for the rest of the close motion.
void runsAsTheKeyboardLeaves(QWindow &surface)
{
    focus(&surface);
    KeyboardHandover handover;
    int ran = 0;
    handover.then([&] {
        ++ran;
    });
    spin(100);
    CHECK(ran == 0);
    focus(nullptr);
    spin(1000, [&] {
        return ran > 0;
    });
    CHECK(ran == 1);
    handover.surfaceGone();
    spin(100);
    CHECK(ran == 1);
}

/// A pie that never got the keyboard (chosen from before KWin gave it):
/// not at once either, KWin may be giving it now.
void waitsWithoutTheKeyboardToo()
{
    focus(nullptr);
    spin(50);
    KeyboardHandover handover;
    int ran = 0;
    handover.then([&] {
        ++ran;
    });
    spin(200);
    CHECK(ran == 0);
    handover.surfaceGone();
    spin(1000, [&] {
        return ran > 0;
    });
    CHECK(ran == 1);
}

/// The host is gone meanwhile: nothing runs.
void neverOnceItIsGone(QWindow &surface)
{
    focus(&surface);
    int ran = 0;
    auto handover = std::make_unique<KeyboardHandover>();
    handover->then([&] {
        ++ran;
    });
    handover->surfaceGone();
    handover.reset();
    focus(nullptr);
    spin(100);
    CHECK(ran == 0);
}
} // namespace

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    QWindow surface;
    surface.resize(200, 100);
    surface.show();
    waitsForTheSurfaceToGo(surface);
    runsAsTheKeyboardLeaves(surface);
    waitsWithoutTheKeyboardToo();
    neverOnceItIsGone(surface);
    return failures ? 1 : 0;
}

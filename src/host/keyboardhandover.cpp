// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "keyboardhandover.h"

#include <memory>
#include <utility>

#include <QGuiApplication>
#include <QPointer>

#include <wayland-client.h>

namespace ticktock::contextpies
{

namespace
{
/// One wl_display.sync under way.
struct Sync {
    QPointer<QObject> context;
    std::function<void()> run;
};

void syncDone(void *data, wl_callback *callback, uint32_t)
{
    const std::unique_ptr<Sync> sync(static_cast<Sync *>(data));
    wl_callback_destroy(callback);
    if (sync->context) {
        sync->run();
    }
}

constexpr wl_callback_listener syncListener = {syncDone};
}

KeyboardHandover::KeyboardHandover(QObject *parent)
    : QObject(parent)
{
    // Queued: Qt may also say so from inside QWindow::hide(), before the
    // unmap is sent.
    connect(
        qGuiApp, &QGuiApplication::focusWindowChanged, this,
        [this] {
            if (!QGuiApplication::focusWindow()) {
                runOnceCompositorCaughtUp();
            }
        },
        Qt::QueuedConnection);
}

void KeyboardHandover::then(std::function<void()> run)
{
    if (run) {
        m_waiting.push_back(std::move(run));
    }
}

void KeyboardHandover::surfaceGone()
{
    runOnceCompositorCaughtUp();
}

void KeyboardHandover::runOnceCompositorCaughtUp()
{
    if (m_waiting.empty()) {
        return;
    }
    auto run = [waiting = std::exchange(m_waiting, {})] {
        for (const auto &each : waiting) {
            each();
        }
    };
    auto *wayland = qGuiApp->nativeInterface<QNativeInterface::QWaylandApplication>();
    wl_callback *callback = wayland && wayland->display() ? wl_display_sync(wayland->display()) : nullptr;
    if (!callback) { // no Wayland here (the offscreen tests)
        QMetaObject::invokeMethod(this, std::move(run), Qt::QueuedConnection);
        return;
    }
    // On the display's own queue, which Qt dispatches in this thread.
    wl_callback_add_listener(callback, &syncListener, new Sync{this, std::move(run)});
    wl_display_flush(wayland->display());
}

} // namespace ticktock::contextpies

// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "keyboardback.h"

#include <memory>
#include <utility>

#include <QGuiApplication>
#include <QTimer>
#include <QWindow>

namespace ticktock::qtbridge
{

void afterKeyboardBack(QObject *context, std::function<void()> run, int timeoutMs)
{
    if (!context || !run) {
        return;
    }
    if (QGuiApplication::focusWindow()) {
        run();
        return;
    }
    // Owned by the context: gone with it, and with it the connection and the
    // timer. The first of the two runs the choice; the other finds it taken.
    auto *waiter = new QObject(context);
    auto pending = std::make_shared<std::function<void()>>(std::move(run));
    const auto fire = [waiter, pending] {
        if (!*pending) {
            return;
        }
        const std::function<void()> chosen = std::exchange(*pending, nullptr);
        waiter->deleteLater();
        chosen();
    };
    QObject::connect(qGuiApp, &QGuiApplication::focusWindowChanged, waiter, [fire](QWindow *window) {
        if (window) {
            fire();
        }
    });
    QTimer::singleShot(timeoutMs, waiter, fire);
}

} // namespace ticktock::qtbridge

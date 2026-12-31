// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "onscreenkeyboard.h"

#include <memory>
#include <utility>

#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusServiceWatcher>
#include <QDBusVariant>
#include <QGuiApplication>
#include <QTimer>
#include <QWindow>

using namespace Qt::StringLiterals;

namespace ticktock::contextpies
{

namespace
{
const QString keyboardPath = u"/VirtualKeyboard"_s;
const QString keyboardInterface = u"org.kde.kwin.VirtualKeyboard"_s;
const QString properties = u"org.freedesktop.DBus.Properties"_s;
/// How long a keyboard this program turned on may take to come up before it
/// is turned off again (KWin starts the keyboard's program when it is on).
constexpr int neverShownMs = 10000;
}

void afterKeyboardLeft(QObject *context, std::function<void()> run, int timeoutMs)
{
    if (!context || !run) {
        return;
    }
    if (!QGuiApplication::focusWindow()) {
        run();
        return;
    }
    // Owned by the context: gone with it, and with it the connection and the
    // timer. The first of the two runs it; the other finds it taken.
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
        if (!window) {
            fire();
        }
    });
    QTimer::singleShot(timeoutMs, waiter, fire);
}

OnScreenKeyboard::OnScreenKeyboard(const QDBusConnection &bus, const QString &service, QObject *parent)
    : QObject(parent)
    , m_bus(bus)
    , m_service(service)
{
    auto *watcher = new QDBusServiceWatcher(m_service, m_bus, QDBusServiceWatcher::WatchForOwnerChange, this);
    connect(watcher, &QDBusServiceWatcher::serviceOwnerChanged, this, &OnScreenKeyboard::read);
    for (const QString &signal : {u"availableChanged"_s, u"visibleChanged"_s, u"enabledChanged"_s, u"activeChanged"_s, u"modeChanged"_s}) {
        m_bus.connect(m_service, keyboardPath, keyboardInterface, signal, this, SLOT(read()));
    }
    m_neverShown = new QTimer(this);
    m_neverShown->setSingleShot(true);
    m_neverShown->setInterval(neverShownMs);
    connect(m_neverShown, &QTimer::timeout, this, [this] {
        if (m_turnedOn && !m_shownSinceOn) {
            qInfo("tick-tock-context-pies: the on-screen keyboard did not come up; turned off again");
            turnBackOff();
        }
    });
    read();
}

void OnScreenKeyboard::read()
{
    const int generation = ++m_generation;
    QDBusMessage all = QDBusMessage::createMethodCall(m_service, keyboardPath, properties, u"GetAll"_s);
    all << keyboardInterface;
    auto *w = new QDBusPendingCallWatcher(m_bus.asyncCall(all), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this, generation](QDBusPendingCallWatcher *c) {
        c->deleteLater();
        if (generation != m_generation) {
            return;
        }
        const QDBusPendingReply<QVariantMap> reply = *c;
        const QVariantMap p = reply.isValid() ? reply.value() : QVariantMap();
        const bool available = p.value(u"available"_s).toBool();
        const bool visible = p.value(u"visible"_s).toBool();
        m_enabled = p.value(u"enabled"_s, true).toBool();
        m_hasMode = p.contains(u"mode"_s);
        m_mode = p.value(u"mode"_s, 1).toInt();
        if (m_turnedOn) {
            if (visible) {
                m_shownSinceOn = true;
                m_neverShown->stop();
            } else if (m_shownSinceOn) {
                turnBackOff(); // hidden again: as it was before the item
            }
        }
        if (available != m_available || visible != m_visible) {
            m_available = available;
            m_visible = visible;
            Q_EMIT changed();
        }
    });
}

void OnScreenKeyboard::set(const QString &name, const QVariant &value)
{
    QDBusMessage call = QDBusMessage::createMethodCall(m_service, keyboardPath, properties, u"Set"_s);
    call << keyboardInterface << name << QVariant::fromValue(QDBusVariant(value));
    m_bus.asyncCall(call);
}

void OnScreenKeyboard::turnBackOff()
{
    m_turnedOn = false;
    m_shownSinceOn = false;
    m_neverShown->stop();
    set(m_restoreName, m_restoreValue);
}

void OnScreenKeyboard::show()
{
    // The same connection keeps the order: KWin has the change before
    // forceActivate().
    const auto turnOn = [this](const QString &name, const QVariant &on, const QVariant &before) {
        set(name, on);
        if (!m_turnedOn) { // already turned on by an earlier show: keep what to put back
            m_restoreName = name;
            m_restoreValue = before;
        }
        m_turnedOn = true;
        m_shownSinceOn = false;
        m_neverShown->start();
    };
    if (!m_hasMode && !m_enabled) {
        // KWin 6.6 runs the keyboard only while it is on (and shows it once
        // its program is up, InputMethod::setPanel()).
        turnOn(u"enabled"_s, true, false);
        m_enabled = true;
    } else if (m_hasMode && m_mode != 2) {
        // KWin 6.7 lets forceActivate() show it only where it would show by
        // itself (shouldShowOnActive(): mode 2, any input); 6.8 shows it
        // anyway, where this changes nothing.
        turnOn(u"mode"_s, 2, m_mode);
        m_mode = 2;
    }
    m_bus.asyncCall(QDBusMessage::createMethodCall(m_service, keyboardPath, keyboardInterface, u"forceActivate"_s));
}

void OnScreenKeyboard::hide()
{
    set(u"active"_s, false);
}

} // namespace ticktock::contextpies

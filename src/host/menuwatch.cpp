// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "menuwatch.h"

#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCall>
#include <QDBusPendingCallWatcher>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace ticktock::contextpies
{

ReadPace::ReadPace(std::function<void()> read, QObject *parent)
    : QObject(parent)
    , m_read(std::move(read))
{
    m_due.setSingleShot(true);
    connect(&m_due, &QTimer::timeout, this, [this] {
        m_changed = false;
        m_reading = true;
        m_last.start();
        m_read();
    });
}

void ReadPace::start()
{
    m_started = true;
    next();
}

void ReadPace::changed()
{
    m_changed = true;
    next();
}

void ReadPace::done()
{
    m_reading = false;
    next();
}

void ReadPace::next()
{
    if (!m_started || !m_changed || m_reading || m_due.isActive()) {
        return;
    }
    const qint64 since = m_last.isValid() ? m_last.elapsed() : interval;
    m_due.start(int(std::max<qint64>(collect, interval - since)));
}

MenuWatch::MenuWatch(const QString &service, const QString &path, std::function<void(const DBusMenuNode &menu)> read, QObject *parent)
    : QObject(parent)
    , m_service(service)
    , m_path(path)
    , m_read(std::move(read))
    , m_pace([this] {
        ask();
    })
{
    // Qt ends both with this object.
    for (const QString &signal : {u"LayoutUpdated"_s, u"ItemsPropertiesUpdated"_s}) {
        QDBusConnection::sessionBus().connect(service, path, u"com.canonical.dbusmenu"_s, signal, this, SLOT(menuChanged()));
    }
}

void MenuWatch::start()
{
    m_pace.start();
}

void MenuWatch::chosen()
{
    if (m_asking) {
        m_outdated = true;
        m_pace.changed();
    }
}

void MenuWatch::menuChanged()
{
    m_pace.changed();
}

void MenuWatch::ask()
{
    m_asking = true;
    m_outdated = false;
    QDBusMessage m = QDBusMessage::createMethodCall(m_service, m_path, u"com.canonical.dbusmenu"_s, u"GetLayout"_s);
    m << 0 << -1 << QStringList();
    auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(m, 1000), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this](QDBusPendingCallWatcher *call) {
        call->deleteLater();
        m_asking = false;
        const QDBusMessage reply = call->reply();
        const bool outdated = m_outdated;
        m_pace.done();
        if (!outdated && reply.type() == QDBusMessage::ReplyMessage && reply.arguments().size() >= 2) {
            const auto read = m_read; // it may end this object
            read(readDBusMenuLayout(reply.arguments().at(1).value<QDBusArgument>()));
        }
    });
}

} // namespace ticktock::contextpies

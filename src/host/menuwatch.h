// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include "menureaders.h"

#include <QElapsedTimer>
#include <QObject>
#include <QTimer>

#include <functional>

// Following an app's DBusMenu while its pie is open (rule 2.23). An app may
// change its menu many times a second (a download's progress in a tray menu):
// its changes are collected, and the menu is read a few times a second at most.

namespace ticktock::contextpies
{

/// When to read a menu that changes: never while one reading is under way,
/// soon after a first change, and no more often than every `interval`.
class ReadPace : public QObject
{
    Q_OBJECT

public:
    static constexpr int collect = 40; ///< ms: several changes at once are one.
    static constexpr int interval = 300; ///< ms from one reading to the next.

    /// `read` starts a reading; done() says it is over.
    explicit ReadPace(std::function<void()> read, QObject *parent = nullptr);

    /// From now on it may be read; a change before this waits for it.
    void start();
    /// The app changed its menu.
    void changed();
    void done();

private:
    void next();

    std::function<void()> m_read;
    QTimer m_due;
    QElapsedTimer m_last; ///< Since the last reading began.
    bool m_started = false;
    bool m_changed = false;
    bool m_reading = false;
};

/// Hears what an app changes in one DBusMenu, for as long as this object lives,
/// and reads the menu again. Make it before the menu is first read, so nothing
/// is missed, and start() it once its pie is open.
class MenuWatch : public QObject
{
    Q_OBJECT

public:
    /// `read` gets the whole menu after a change.
    MenuWatch(const QString &service, const QString &path, std::function<void(const DBusMenuNode &menu)> read, QObject *parent = nullptr);

    void start();
    /// The person chose something in the menu just now: an answer still on its
    /// way says how it was before, and is not used.
    void chosen();

public Q_SLOTS:
    /// DBusMenu's LayoutUpdated (entries) and ItemsPropertiesUpdated (a label,
    /// an icon, a state).
    void menuChanged();

private:
    void ask();

    QString m_service, m_path;
    std::function<void(const DBusMenuNode &menu)> m_read;
    ReadPace m_pace;
    bool m_asking = false;
    bool m_outdated = false; ///< chosen() while asking.
};

} // namespace ticktock::contextpies

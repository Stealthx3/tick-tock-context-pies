// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// contextpies-test-trayapp <log file> watcher: a minimal StatusNotifierWatcher,
// as the session's tray host would run one (KStatusNotifierItem goes out over
// D-Bus only when a watcher with a registered host exists). It writes each
// registered item's D-Bus name to the log.
//
// contextpies-test-trayapp <log file> window: an ordinary window titled
// "TT Window", for the title bar's window pie.
//
// contextpies-test-trayapp <log file> first|second: a tray app made the way
// real KDE apps make one (KStatusNotifierItem, whose menu goes out over
// DBusMenu), for the end-to-end test. Its first run has Open, a checkable Mute
// and Settings; its second run builds the menu in another order, without Mute,
// so its DBusMenu ids differ: the pie must keep every slice in its place
// anyway (rule 2.30). KStatusNotifierItem adds the standard Quit. Logs
// "ready", "open", "settings" and "mute on|off".

#include <QApplication>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QFile>
#include <QMenu>
#include <QWidget>

#include <KStatusNotifierItem>

class Watcher : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.kde.StatusNotifierWatcher")
    Q_PROPERTY(bool IsStatusNotifierHostRegistered READ yes)
    Q_PROPERTY(int ProtocolVersion READ version)
    Q_PROPERTY(QStringList RegisteredStatusNotifierItems READ items)

public:
    explicit Watcher(QString logPath)
        : m_log(std::move(logPath))
    {
    }
    bool yes() const
    {
        return true;
    }
    int version() const
    {
        return 0;
    }
    QStringList items() const
    {
        return m_items;
    }

public Q_SLOTS:
    void RegisterStatusNotifierItem(const QString &service, const QDBusMessage &message)
    {
        // A path alone means the caller's own name (the StatusNotifierItem spec).
        const QString name = service.startsWith(u'/') ? message.service() : service;
        m_items << name;
        QFile f(m_log);
        if (f.open(QIODevice::Append)) {
            f.write(name.toUtf8() + '\n');
        }
        Q_EMIT StatusNotifierItemRegistered(name);
    }
    void RegisterStatusNotifierHost(const QString &)
    {
    }

Q_SIGNALS:
    void StatusNotifierItemRegistered(const QString &service);
    void StatusNotifierItemUnregistered(const QString &service);
    void StatusNotifierHostRegistered();

private:
    QString m_log;
    QStringList m_items;
};

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    if (argc < 3) {
        return 2;
    }
    const QString logPath = QString::fromLocal8Bit(argv[1]);
    if (qstrcmp(argv[2], "watcher") == 0) {
        Watcher watcher(logPath);
        QDBusConnection bus = QDBusConnection::sessionBus();
        if (!bus.registerObject(QStringLiteral("/StatusNotifierWatcher"), &watcher, QDBusConnection::ExportAllContents)
            || !bus.registerService(QStringLiteral("org.kde.StatusNotifierWatcher"))) {
            return 1;
        }
        return app.exec();
    }
    if (qstrcmp(argv[2], "window") == 0) {
        QWidget window;
        window.setWindowTitle(QStringLiteral("TT Window"));
        window.resize(600, 400);
        window.show();
        return app.exec();
    }
    const bool second = qstrcmp(argv[2], "second") == 0;
    const auto log = [logPath](const QByteArray &line) {
        QFile f(logPath);
        if (f.open(QIODevice::Append)) {
            f.write(line + '\n');
        }
    };
    KStatusNotifierItem item(QStringLiteral("ticktock-test-tray"));
    item.setTitle(QStringLiteral("Test tray"));
    item.setIconByName(QStringLiteral("dialog-information"));
    item.setCategory(KStatusNotifierItem::ApplicationStatus);
    item.setStatus(KStatusNotifierItem::Active);

    auto *menu = new QMenu;
    const auto addOpen = [&] {
        QObject::connect(menu->addAction(QStringLiteral("Open")), &QAction::triggered, [&] {
            log("open");
        });
    };
    const auto addSettings = [&] {
        QObject::connect(menu->addAction(QStringLiteral("Settings")), &QAction::triggered, [&] {
            log("settings");
        });
    };
    if (second) {
        addSettings();
        addOpen();
    } else {
        addOpen();
        QAction *mute = menu->addAction(QStringLiteral("Mute"));
        mute->setCheckable(true);
        QObject::connect(mute, &QAction::toggled, [&](bool on) {
            log(on ? "mute on" : "mute off");
        });
        addSettings();
    }
    item.setContextMenu(menu);
    log("ready");
    return app.exec();
}

#include "trayapp.moc"

// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// tick-tock-context-pies: opens context pies from the menus apps publish.
// D-Bus service org.ticktock.ContextPies, object /ContextPies:
//
//   ShowMenu(service, path, app, title, targetKind, x, y)  any DBusMenu: the
//       dynamic fallback pie (maintainer decision 2026-11-30) for an element
//       with no case-specific pie, and the Qt bridge's menus
//   ShowTrayMenu(service, path, x, y)  a StatusNotifierItem's own menu (rule 2.37)
//   ShowFileActions(urls, x, y)        a file's KFileItemActions
//   Dismiss()
//
// Each returns whether a pie opened. Slices keep their places per app and
// target kind (rule 2.30): the slot memory is kept in
// $XDG_STATE_HOME/tick-tock/context-pie-slots (PLACEHOLDER location until the
// settings storage is decided). The properties and SlicePoint() are for the
// end-to-end tests.

#include "menureaders.h"

#include <slotmemory.h>

#include <QAction>
#include <QApplication>
#include <QCommandLineParser>
#include <QDBusConnection>
#include <QDBusError>
#include <QDir>
#include <QFile>
#include <QMenu>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickWindow>
#include <QScreen>
#include <QStandardPaths>
#include <QUrl>
#include <QtMath>

#include <LayerShellQt/Window>

#include <memory>

using namespace Qt::StringLiterals;
using namespace ticktock::contextpies;

class ContextPieHost : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.ticktock.ContextPies")
    Q_PROPERTY(bool PieOpen READ pieOpen)
    Q_PROPERTY(QString Hub READ hub)
    Q_PROPERTY(QString Slices READ slices)
    Q_PROPERTY(QString SliceIds READ sliceIds)
    Q_PROPERTY(QString SliceAngles READ sliceAngles)
    Q_PROPERTY(QString LastAction READ lastAction)
    Q_PROPERTY(QString MenuDocument READ menuDocument)

public:
    ContextPieHost(QQmlEngine *engine, QObject *parent = nullptr)
        : QObject(parent)
        , m_engine(engine)
        , m_component(engine, QUrl(u"qrc:/qt/qml/org/ticktock/contextpieshost/ContextPieSurface.qml"_s))
    {
        if (m_component.isError()) {
            qWarning().noquote() << m_component.errorString();
        }
        QFile f(memoryPath());
        if (f.open(QIODevice::ReadOnly)) {
            m_memory.load(f.readAll().toStdString());
        }
    }

    // ---- Run from the QML surface ----------------------------------------
    Q_INVOKABLE void run(const QVariant &path, const QString &actionType, const QVariantMap &args, bool flip, bool checked)
    {
        Q_UNUSED(path)
        m_lastAction = u"%1 %2%3"_s.arg(actionType, args.value(u"action"_s).toString(), flip ? (checked ? u" on"_s : u" off"_s) : QString());
        const QString ref = args.value(u"ref"_s).toString();
        if (actionType == u"dbusmenu.event"_s) {
            // A flip is a click as well: the app toggles its own check item.
            sendDBusMenuClicked(args.value(u"service"_s).toString(), args.value(u"path"_s).toString(), ref.toInt());
        } else if (actionType == u"qmenu.trigger"_s && m_files) {
            if (QAction *a = qmenuAction(m_files->menu(), ref)) {
                a->trigger();
            }
        }
    }
    Q_INVOKABLE void pieClosed()
    {
        if (m_window) {
            m_window->hide();
            m_window->deleteLater();
            m_window = nullptr;
        }
        // The file actions stay until the next opening: a chosen QAction may
        // still be starting its app.
    }

public Q_SLOTS:
    bool ShowMenu(const QString &service, const QString &path, const QString &app, const QString &title, const QString &targetKind, int x, int y)
    {
        const auto node = fetchDBusMenu(service, path);
        if (!node) {
            return false;
        }
        SourceMenu m = dbusMenuSource(*node, service, path);
        m.title = title.toStdString();
        TranslateOptions o;
        o.app = (app.isEmpty() ? service : app).toStdString();
        o.targetKind = (targetKind.isEmpty() ? u"menu"_s : targetKind).toStdString();
        return open(m, o, x, y);
    }

    bool ShowTrayMenu(const QString &service, const QString &path, int x, int y)
    {
        const auto item = readTrayItem(service, path);
        if (!item) {
            return false;
        }
        const auto node = fetchDBusMenu(service, item->menuPath);
        if (!node) {
            return false;
        }
        SourceMenu m = dbusMenuSource(*node, service, item->menuPath);
        m.title = (item->title.isEmpty() ? item->id : item->title).toStdString();
        m.description = item->status.toStdString(); // PLACEHOLDER: the SNI status word, not designed wording
        TranslateOptions o;
        o.app = item->id.toStdString();
        o.targetKind = "tray";
        // PLACEHOLDER: a ring at (x, y). Rule 2.37's fan from the tray icon is
        // The Timepiece's placement (Shape::Fan when it uses this translator).
        return open(m, o, x, y);
    }

    bool ShowFileActions(const QStringList &urls, int x, int y)
    {
        QList<QUrl> list;
        for (const QString &u : urls) {
            list << QUrl::fromUserInput(u);
        }
        auto files = std::make_unique<FileActions>(list);
        SourceMenu m = qmenuSource(files->menu());
        m.title = files->title().toStdString();
        m.description = files->description().toStdString();
        TranslateOptions o;
        o.app = "kfileitemactions";
        o.targetKind = files->targetKind().toStdString();
        m_files = std::move(files);
        return open(m, o, x, y);
    }

    void Dismiss()
    {
        if (m_window) {
            QMetaObject::invokeMethod(m_window->property("contextPie").value<QObject *>(), "dismiss");
        }
    }

    /// A point that aims the slice named `label` in the newest open level ("x,y"), or "".
    QString SlicePoint(const QString &label) const
    {
        const QVariantMap l = newestLevel();
        const QVariantList slices = l.value(u"slices"_s).toList();
        for (int i = 0; i < slices.size(); ++i) {
            const QVariantMap sl = slices.at(i).toMap();
            if (sl.value(u"label"_s).toString() != label) {
                continue;
            }
            const double x = l.value(u"x"_s).toDouble(), y = l.value(u"y"_s).toDouble();
            if (l.value(u"form"_s).toInt() == 3) { // a list
                return u"%1,%2"_s.arg(qRound(x + 20)).arg(qRound(y + l.value(u"rowHeight"_s).toDouble() * (i + 0.5)));
            }
            const double r = (l.value(u"innerRadius"_s).toDouble() + l.value(u"radius"_s).toDouble()) / 2;
            const double a = qDegreesToRadians(sl.value(u"center"_s).toDouble());
            return u"%1,%2"_s.arg(qRound(x + r * std::sin(a))).arg(qRound(y - r * std::cos(a)));
        }
        return {};
    }

    /// Saves what the pie draws to a PNG file (tests).
    bool Snapshot(const QString &path)
    {
        return m_window && m_window->isVisible() && m_window->grabWindow().save(path);
    }

private:
    static QString memoryPath()
    {
        return QStandardPaths::writableLocation(QStandardPaths::GenericStateLocation) + u"/tick-tock/context-pie-slots"_s;
    }

    void saveMemory()
    {
        const QString p = memoryPath();
        QDir().mkpath(QFileInfo(p).absolutePath());
        QFile f(p);
        if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            f.write(QByteArray::fromStdString(m_memory.save()));
        }
    }

    bool open(const SourceMenu &menu, TranslateOptions options, int x, int y)
    {
        if (menu.items.empty()) {
            return false;
        }
        options.memory = &m_memory;
        m_document = QString::fromStdString(toMenuDocument(translate(menu, options)));
        saveMemory();

        if (m_window) {
            m_window->hide();
            m_window->deleteLater();
        }
        QObject *obj = m_component.createWithInitialProperties({{u"host"_s, QVariant::fromValue<QObject *>(this)}});
        m_window = qobject_cast<QQuickWindow *>(obj);
        if (!m_window) {
            delete obj;
            qWarning().noquote() << m_component.errorString();
            return false;
        }
        QScreen *screen = QGuiApplication::primaryScreen();
        m_window->setScreen(screen);
        m_window->setGeometry(screen->geometry());
        auto *layer = LayerShellQt::Window::get(m_window);
        layer->setLayer(LayerShellQt::Window::LayerOverlay);
        layer->setAnchors(LayerShellQt::Window::Anchors(LayerShellQt::Window::AnchorTop | LayerShellQt::Window::AnchorBottom | LayerShellQt::Window::AnchorLeft
                                                        | LayerShellQt::Window::AnchorRight));
        layer->setExclusiveZone(-1);
        layer->setKeyboardInteractivity(LayerShellQt::Window::KeyboardInteractivityExclusive);
        layer->setScope(u"tick-tock-context-pie"_s);
        m_window->show();

        bool ok = false;
        QObject *pie = m_window->property("contextPie").value<QObject *>();
        QMetaObject::invokeMethod(pie, "openMenu", Q_RETURN_ARG(bool, ok), Q_ARG(QString, m_document), Q_ARG(qreal, x), Q_ARG(qreal, y));
        if (!ok) {
            qWarning().noquote() << "the engine refused the menu:" << pieController()->property("error").toString();
            pieClosed();
        }
        return ok;
    }

    QObject *pieController() const
    {
        return m_window ? m_window->property("pie").value<QObject *>() : nullptr;
    }
    QVariantMap newestLevel() const
    {
        QObject *pie = pieController();
        const QVariantList levels = pie ? pie->property("levels").toList() : QVariantList();
        return levels.isEmpty() ? QVariantMap() : levels.last().toMap();
    }
    QString joinSlices(const QString &key) const
    {
        QStringList out;
        for (const QVariant &v : newestLevel().value(u"slices"_s).toList()) {
            out << v.toMap().value(key).toString();
        }
        return out.join(u'|');
    }

    bool pieOpen() const
    {
        QObject *pie = pieController();
        return pie && pie->property("open").toBool();
    }
    QString hub() const
    {
        QObject *pie = pieController();
        return pie ? pie->property("hubLabel").toString() + u" · "_s + pie->property("hubDescription").toString() : QString();
    }
    QString slices() const
    {
        return joinSlices(u"label"_s);
    }
    QString sliceIds() const
    {
        return joinSlices(u"id"_s);
    }
    QString sliceAngles() const
    {
        QStringList out;
        for (const QVariant &v : newestLevel().value(u"slices"_s).toList()) {
            const QVariantMap m = v.toMap();
            out << u"%1@%2%3"_s.arg(m.value(u"id"_s).toString())
                       .arg(qRound(m.value(u"center"_s).toDouble()))
                       .arg(m.value(u"enabled"_s).toBool() ? QString() : u" dim"_s);
        }
        return out.join(u'|');
    }
    QString lastAction() const
    {
        return m_lastAction;
    }
    QString menuDocument() const
    {
        return m_document;
    }

    QQmlEngine *m_engine;
    QQmlComponent m_component;
    QQuickWindow *m_window = nullptr;
    SlotMemory m_memory;
    std::unique_ptr<FileActions> m_files;
    QString m_document;
    QString m_lastAction;
};

int main(int argc, char **argv)
{
    // QApplication: KFileItemActions builds QMenus.
    QApplication app(argc, argv);
    app.setApplicationName(u"tick-tock-context-pies"_s);
    app.setQuitOnLastWindowClosed(false);
    // A finished KIO job (an app launched from a file's actions) would
    // otherwise quit a program that has no window open.
    app.setQuitLockEnabled(false);
    QCommandLineParser parser;
    parser.setApplicationDescription(u"Tick-Tock's context pies, opened over D-Bus (org.ticktock.ContextPies)"_s);
    parser.addHelpOption();
    parser.process(app);

    QQmlEngine engine;
    ContextPieHost host(&engine);
    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.registerObject(u"/ContextPies"_s, &host, QDBusConnection::ExportAllSlots | QDBusConnection::ExportAllProperties)
        || !bus.registerService(u"org.ticktock.ContextPies"_s)) {
        qCritical().noquote() << "cannot take org.ticktock.ContextPies on the session bus:" << bus.lastError().message();
        return 1;
    }
    return app.exec();
}

#include "main.moc"

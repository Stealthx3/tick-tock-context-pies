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
//   CrashForTest()                     a real fault, only with TICKTOCK_TEST_CRASH set (tests)
//
// Each returns whether a pie opened. Slices keep their places per app and
// target kind (rule 2.30): the slot memory is kept in
// $XDG_STATE_HOME/tick-tock/context-pie-slots (PLACEHOLDER location until the
// settings storage is decided). The properties and SlicePoint() are for the
// end-to-end tests.

#include "menureaders.h"
#include "contextmenusettings.h"
#include "pieinvoke.h"
#include "formlayouts.h"
#include "latecontent.h"
#include "menuwatch.h"
#include "keyboardhandover.h"
#include "onscreenkeyboard.h"
#include "secondfinger.h"

#include <classiclist.h>
#include <slotmemory.h>
#include <filepie.h>
#include <viewpie.h>
#include <appiconpie.h>
#include <gamepie.h>
#include <imagepie.h>
#include <layout.h>
#include <linkpie.h>
#include <textpie.h>
#include <windowpie.h>

#include <QAction>
#include <QApplication>
#include <QCommandLineParser>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusContext>
#include <QDBusError>
#include <QDBusMessage>
#include <QDBusPendingCall>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusReply>
#include <QDBusServiceWatcher>
#include <QDBusVariant>
#include <QDateTime>
#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QHash>
#include <QThread>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPointer>
#include <QTimer>
#include <QMenu>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QScreen>
#include <QStandardPaths>
#include <QUrl>
#include <QtMath>

#include <KIO/CopyJob>
#include <KIO/DeleteJob>
#include <KIO/ApplicationLauncherJob>
#include <KIO/OpenUrlJob>
#include <KConfigGroup>
#include <KService>
#include <KSharedConfig>
#include <KWindowSystem>
#ifdef TICKTOCK_HAVE_KCRASH
#include <KCrash>
#include <crashguard.h>
#endif
#include <KIO/JobUiDelegateFactory>
#include <KIO/Paste>
#include <KIO/PasteJob>
#include <KIO/RenameFileDialog>
#include <KFileItem>
#include <KFileUtils>
#include <QFileDialog>
#include <KIO/CommandLauncherJob>
#include <KPropertiesDialog>
#include <LayerShellQt/Window>
#if TICKTOCK_HAVE_TASKMANAGER
#include <taskmanager/abstracttasksmodel.h>
#include <taskmanager/waylandtasksmodel.h>
#endif
#include <QClipboard>
#include <QMimeData>

#include <QLineF>
#include <QSet>

#include <functional>
#include <optional>
#include <utility>
#include <memory>

using namespace Qt::StringLiterals;
using namespace ticktock::contextpies;

namespace
{
/// Where the Qt bridge (src/qtbridge) puts the menus it exports in an app.
constexpr QLatin1StringView qtBridgePath("/org/ticktock/qtbridge/");

/// A fixed pie's arrangement (ticktockrc [Layouts] <pie id>), read at each
/// opening so a change in System Settings applies to the next pie.
std::vector<std::string> layoutEntries(const char *id)
{
    const KSharedConfig::Ptr config = KSharedConfig::openConfig(u"ticktockrc"_s);
    config->reparseConfiguration();
    std::vector<std::string> out;
    const QStringList list = config->group(u"Layouts"_s).readEntry(id, QStringList());
    for (const QString &e : list) {
        out.push_back(e.trimmed().toStdString());
    }
    return out;
}

/// What an entry does, to know it again in another place of the same menu: its
/// action, or its id where it has none (a dimmed one).
QByteArray deedOf(const QJsonObject &item)
{
    const QJsonObject action = item.value(u"action"_s).toObject();
    return action.isEmpty() ? item.value(u"id"_s).toString().toUtf8() : QJsonDocument(action).toJson(QJsonDocument::Compact);
}

/// The More of a long menu, or of a built-in pie: it holds what its level has too.
bool isMore(const QJsonObject &item)
{
    const QString id = item.value(u"id"_s).toString();
    return id == QLatin1String(moreId) || id == u"more"_s;
}

void deedsOf(const QJsonObject &menu, QSet<QByteArray> &out)
{
    const QJsonArray items = menu.value(u"items"_s).toArray();
    for (const QJsonValue &v : items) {
        const QJsonObject item = v.toObject();
        if (!isMore(item)) {
            if (item.contains(u"items"_s)) {
                deedsOf(item, out);
            } else {
                out << deedOf(item);
            }
        }
    }
}

/// `item` without the entries whose deed is in `shown`; empty when that is all.
QJsonObject without(QJsonObject item, const QSet<QByteArray> &shown)
{
    if (!item.contains(u"items"_s)) {
        return shown.contains(deedOf(item)) ? QJsonObject() : item;
    }
    QJsonArray rest;
    const QJsonArray items = item.value(u"items"_s).toArray();
    for (const QJsonValue &v : items) {
        if (const QJsonObject left = without(v.toObject(), shown); !left.isEmpty()) {
            rest << left;
        }
    }
    if (rest.isEmpty()) {
        return {};
    }
    item[u"items"_s] = rest;
    return item;
}

/// A menu without what More repeats (rule 2.21: it holds the pie's own entries
/// too, and those inside its categories), so the search lists each once.
QJsonObject withoutRepeats(QJsonObject menu)
{
    QSet<QByteArray> shown;
    deedsOf(menu, shown);
    QJsonArray out;
    const QJsonArray items = menu.value(u"items"_s).toArray();
    for (const QJsonValue &v : items) {
        QJsonObject item = v.toObject();
        if (isMore(item)) {
            item = without(item, shown);
        }
        if (!item.isEmpty()) {
            out << (item.contains(u"items"_s) ? withoutRepeats(item) : item);
        }
    }
    menu[u"items"_s] = out;
    return menu;
}

/// A category pie's document, its categories arranged as `id` says.
QString arrangedDocument(Slice pie, const char *id)
{
    const std::vector<Slice> catalog = pie.items;
    arrangeSlices(pie.items, catalog, layoutEntries(id));
    return withFormLayouts(QString::fromStdString(toMenuDocument(pie)), id);
}

/// Whether this process's pie is still the session's open pie: it owns
/// org.ticktock.ActivePie, which a newer pie takes before its surface shows
/// (tick-tock-pie-engine docs/one-pie.md). Without a session bus, it is.
bool ownsActivePie()
{
    const QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.isConnected() || !bus.interface()) {
        return true;
    }
    const QDBusReply<QString> owner = bus.interface()->serviceOwner(u"org.ticktock.ActivePie"_s);
    return owner.isValid() && owner.value() == bus.baseService();
}

/// kactivitymanagerd, started now if it is not running, before this host
/// takes calls. KWin picks a window to focus anew when the current activity
/// changes, and also when kactivitymanagerd starts and KWin learns of the
/// first activity. The open pie, a utility window, is not in KWin's focus
/// chain, so it loses the keyboard until it asks for it back, and keys typed
/// in between reach nothing. A Plasma login starts kactivitymanagerd before
/// anything of ours. Where it was not running, the first search typed into a
/// pie started it (KRunner's runners) while the user typed: a key was lost,
/// "tt h" became "t h", and Enter ran another result (tick-tock-home-search#120
/// found the same for the home pie). Up to 3 s; the answer is logged.
void startActivityManager(const QDBusConnection &bus)
{
    if (!bus.isConnected()) {
        return;
    }
    QDBusMessage call = QDBusMessage::createMethodCall(u"org.freedesktop.DBus"_s, u"/org/freedesktop/DBus"_s, u"org.freedesktop.DBus"_s,
                                                       u"StartServiceByName"_s);
    call << u"org.kde.ActivityManager"_s << 0u;
    const QDBusMessage reply = bus.call(call, QDBus::Block, 3000);
    if (reply.type() == QDBusMessage::ErrorMessage) {
        qInfo("tick-tock-context-pies: no activity manager: %s", qPrintable(reply.errorMessage()));
    } else {
        // DBUS_START_REPLY_SUCCESS 1, DBUS_START_REPLY_ALREADY_RUNNING 2
        const uint result = reply.arguments().value(0).toUInt();
        qInfo("tick-tock-context-pies: the activity manager %s", result == 1 ? "started" : "was running");
    }
}

/// Activates the pie's surface again. QWindow::requestActivate() goes through
/// layer-shell-qt, which asks KWin for an activation token only once the app
/// has had a press or a key of its own: a pie opened over D-Bus or by another
/// app's key (the Menu key) has had none, and nothing was asked.
/// KWindowSystem activates the surface with no token, which KWin grants a
/// full-screen overlay surface from Plasma 6.6 on. Both are asked: the token
/// still counts with an older KWin.
void takeKeyboardBack(QWindow *window)
{
    window->requestActivate();
    KWindowSystem::activateWindow(window);
}
} // namespace

class ContextPieHost : public QObject, protected QDBusContext
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.ticktock.ContextPies")
    Q_PROPERTY(bool PieOpen READ pieOpen)
    Q_PROPERTY(QString Hub READ hub)
    Q_PROPERTY(QString Slices READ slices)
    Q_PROPERTY(QString SliceIds READ sliceIds)
    Q_PROPERTY(QString SliceAngles READ sliceAngles) ///< Without the Back slice, as Slices and SliceIds.
    Q_PROPERTY(QString CheckedIds READ checkedIds) ///< The newest level's switches that are on (tests).
    Q_PROPERTY(int LevelForm READ levelForm) ///< The newest level's PieController::Form: 0 a pie, 4 the A to Z reel (tests).
    Q_PROPERTY(QString ReelNames READ reelNames) ///< The open A to Z reel's entries, as it shows them (tests).
    Q_PROPERTY(QString ReelMarker READ reelMarker) ///< The entry at its marker (tests).
    Q_PROPERTY(QString BackSlice READ backSlice) ///< The newest child pie's Back slice, "<label>@<degrees>" (tests).
    Q_PROPERTY(QString LastAction READ lastAction)
    Q_PROPERTY(QString MenuDocument READ menuDocument)
    Q_PROPERTY(QString PieCenter READ pieCenter)
    Q_PROPERTY(bool PieHollow READ pieHollow) ///< The first level is a hollow ring (rule 2.32; tests).
    Q_PROPERTY(QString ZoomKey READ zoomKey) ///< The open pie's remembered-zoom key (tests).
    Q_PROPERTY(bool SearchActive READ searchActive) ///< The search overlay is in the pie's place (rule 2.44; tests).
    Q_PROPERTY(QString SearchChip READ searchChip) ///< The search's target chip (rule 2.48; tests).
    Q_PROPERTY(bool SurfaceClosing READ surfaceClosing) ///< Up only for the close motion (tests).
    Q_PROPERTY(QString SurfaceTitle READ surfaceTitle) ///< The open pie's window title (tests; audit F-19).
    Q_PROPERTY(QString SurfaceScreen READ surfaceScreen) ///< The output the open pie's surface is bound to (tests).
    Q_PROPERTY(double SurfaceScale READ surfaceScale) ///< Its device pixel ratio: 1.25 on a 1.25 output (fractional scale; tests).
    Q_PROPERTY(int SwappingOut READ swappingOut) ///< Surfaces of pies folding away for a newer one in their place (tests; audit F-04).
    Q_PROPERTY(bool SwappedIn READ swappedIn) ///< The open pie took another's place without a bloom (tests).
    Q_PROPERTY(bool ListForm READ listForm) ///< The open menu shows as the themed classic list (rule 2.41; tests).
    Q_PROPERTY(double MotionScale READ motionScale) ///< The open pie's animation speed (AnimationSpeed; tests).
    /// The open pie has the keyboard: its surface is active, no modal window
    /// of this host blocks it, and the pie's input item has the focus. A key
    /// sent before that is lost (tests wait on this, not on PieOpen; audit F-08).
    Q_PROPERTY(bool KeyboardReady READ keyboardReady)

public:
    ContextPieHost(QQmlEngine *engine, QObject *parent = nullptr)
        : QObject(parent)
        , m_engine(engine)
        , m_component(engine, QUrl(u"qrc:/qt/qml/org/ticktock/contextpieshost/ContextPieSurface.qml"_s))
    {
        // Home is done when no pie is open any more (one pie at a time).
        auto *activePie = new QDBusServiceWatcher(u"org.ticktock.ActivePie"_s, QDBusConnection::sessionBus(),
                                                  QDBusServiceWatcher::WatchForUnregistration, this);
        connect(activePie, &QDBusServiceWatcher::serviceUnregistered, this, [this] {
            // Not while this pie gives way: then it is its own name that goes,
            // before home has taken it (askHome).
            if (!m_awaitsHome && (!m_window || m_folding)) {
                releaseHeld();
            }
        });
        // A caller of ExpectStroke that goes ends its stroke: nobody else will.
        m_strokeCaller = new QDBusServiceWatcher(this);
        m_strokeCaller->setConnection(QDBusConnection::sessionBus());
        m_strokeCaller->setWatchMode(QDBusServiceWatcher::WatchForUnregistration);
        connect(m_strokeCaller, &QDBusServiceWatcher::serviceUnregistered, this, [this](const QString &service) {
            if (m_expected && m_expected->service == service) {
                cancelExpected(false);
            }
            if (m_stroke && m_stroke->service == service) {
                endStroke(false);
            }
        });
        m_expectedLimit.setSingleShot(true);
        m_expectedLimit.setInterval(expectedStrokeMs);
        connect(&m_expectedLimit, &QTimer::timeout, this, [this] {
            m_expected.reset();
        });
        if (m_component.isError()) {
            qWarning().noquote() << m_component.errorString();
        }
        // KWin's on-screen keyboard, for the text pie's Show keyboard item.
        // The end-to-end tests stand in for KWin's /VirtualKeyboard under
        // another name (KWin owns its own in the nested session).
        const QString kwin = qEnvironmentVariableIsEmpty("TICKTOCK_TEST_HOOKS") || qEnvironmentVariableIsEmpty("TICKTOCK_TEST_KWIN_SERVICE")
            ? u"org.kde.KWin"_s
            : qEnvironmentVariable("TICKTOCK_TEST_KWIN_SERVICE");
        m_handover = new KeyboardHandover(this);
        m_keyboard = new OnScreenKeyboard(QDBusConnection::sessionBus(), kwin, this);
#if TICKTOCK_HAVE_TASKMANAGER
        // The windows and their app menus (the appmenu protocol, as Plasma's
        // global menu reads them), for the menu-bar pie (ShowMenuBar).
        if (QGuiApplication::platformName().startsWith(u"wayland"_s)) {
            m_tasks = std::make_unique<TaskManager::WaylandTasksModel>();
        }
#endif
    }

    // ---- Run from the QML surface ----------------------------------------
    Q_INVOKABLE void run(const QVariant &path, const QString &actionType, const QVariantMap &args, bool flip, bool checked)
    {
        Q_UNUSED(path)
        m_chose = true;
        m_lastAction = u"%1 %2%3"_s.arg(actionType, args.value(u"action"_s).toString(), flip ? (checked ? u" on"_s : u" off"_s) : QString());
        const QString ref = args.value(u"ref"_s).toString();
        if (actionType == u"dbusmenu.event"_s) {
            const QString service = args.value(u"service"_s).toString();
            const QString menuPath = args.value(u"path"_s).toString();
            const auto click = [service, menuPath, id = ref.toInt()] {
                sendDBusMenuClicked(service, menuPath, id);
            };
            if (!flip && menuPath.startsWith(qtBridgePath)) {
                // A Qt app's own menu: what it runs may need the clipboard,
                // which the app is offered only with the keyboard
                // (src/qtbridge/keyboardback.h).
                afterKeyboardLeft(click);
            } else {
                click(); // a flip is a click as well: the app toggles its own check item
            }
            if (flip && followsMenu()) {
                flipped(args, checked);
            }
        } else if (actionType == u"qmenu.trigger"_s && m_files) {
            if (QAction *a = qmenuAction(m_files->menu(), ref)) {
                a->trigger();
            }
        } else if (actionType.startsWith(u"file."_s)) {
            runFileAction(actionType, args.value(u"urls"_s).toString());
        } else if (actionType.startsWith(u"app."_s)) {
            runAppAction(actionType, args);
        } else if (actionType == QLatin1String(TextSearchAction)) {
            searchFor(args.value(u"text"_s).toString());
        } else if (actionType == QLatin1String(TextKeyboardAction)) {
            showKeyboard(args.value(u"show"_s).toString() == u"true"_s);
        } else if (actionType == QLatin1String(windowactions::MenuBar)) {
            setMenuBarShown(args.value(u"window"_s).toString(), flip, checked);
        } else if (actionType.startsWith(u"window."_s)) {
            runWindowAction(actionType, args, flip, checked);
        }
    }
    /// The hub was clicked (rule 1.4): the home pie opens at (x, y), and,
    /// one pie at a time, this one closes. Its hub leads home (rule 1.5),
    /// through tick-tock-home-search's org.ticktock.Home SummonAt(i x, i y).
    /// Without the home pie on the bus, nothing happens.
    Q_INVOKABLE void goHome(double x, double y)
    {
        // The hub's place on the surface, as a point on the whole desktop.
        x += m_origin.x();
        y += m_origin.y();
        const QString service = u"org.ticktock.Home"_s;
        QDBusConnectionInterface *bus = QDBusConnection::sessionBus().interface();
        if (!bus || !bus->isServiceRegistered(service)) {
            qInfo("tick-tock-context-pies: hub clicked, but no home pie (%s) on the bus", qPrintable(service));
            return;
        }
        // The home pie shows "← <target>" and can come back (ReopenLast), so
        // keep what this pie was, and do not tell its app "closed" yet.
        m_last = Last{m_document, m_zoomKey, m_targetUrls, m_menuService, m_menuPath, m_list, {}, {}};
        if (followsMenu()) {
            m_last->options = m_watched->options;
            m_last->opened = m_watched->opened;
        }
        m_goingHome = true;
        // In its place (motion study "From a context pie to the home pie",
        // 2026-12-16): this pie's slices fold into its hub now, the empty
        // disc stays, and home says when it is on the screen.
        int fold = -1; // as giveWay() declares it: another type is not converted
        QMetaObject::invokeMethod(m_window->property("contextPie").value<QObject *>(), "giveWay", Q_RETURN_ARG(int, fold));
        if (fold >= 0) {
            m_awaitsHome = m_window;
            if (swapOutSurface()) {
                askHome(u"SwapFromContext"_s, {qRound(x), qRound(y), targetLabel(), fold});
                return;
            }
            m_awaitsHome = nullptr;
        }
        askHome(u"SummonFromContext"_s, {qRound(x), qRound(y), targetLabel()});
    }

private:
    /// Asks the home pie to open (goHome): `args` begin with the point.
    void askHome(const QString &method, const QVariantList &args)
    {
        const QString service = u"org.ticktock.Home"_s;
        QDBusMessage m = QDBusMessage::createMethodCall(service, u"/Home"_s, service, method);
        m.setArguments(args);
        auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(m), this);
        connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, service, method, args](QDBusPendingCallWatcher *call) {
            const QDBusPendingReply<bool> reply = *call;
            call->deleteLater();
            const bool unknown = reply.isError() && reply.error().type() == QDBusError::UnknownMethod;
            if (unknown && method == "SwapFromContext"_L1) {
                askHome(u"SummonFromContext"_s, args.first(3)); // an older home
                return;
            }
            const bool gaveWay = m_awaitsHome != nullptr;
            takeAway(std::exchange(m_awaitsHome, nullptr)); // home is seen, or never will be
            if (reply.isValid() && reply.value()) {
                QDBusConnectionInterface *bus = QDBusConnection::sessionBus().interface();
                if (gaveWay && bus && !bus->isServiceRegistered(u"org.ticktock.ActivePie"_s)) {
                    releaseHeld(); // home came and is closed again already
                }
                return;
            }
            if (unknown) {
                QDBusMessage plain = QDBusMessage::createMethodCall(service, u"/Home"_s, service, u"SummonAt"_s);
                plain.setArguments(args.first(2));
                QDBusConnection::sessionBus().asyncCall(plain);
            } else if (gaveWay && ReopenLast(args.at(0).toInt(), args.at(1).toInt())) {
                return; // home did not open: this pie is there again
            }
            // No way back: this pie's app hears "closed" as usual.
            m_goingHome = false;
            releaseHeld();
            m_last.reset();
        });
    }
    /// Takes the surface of a pie that gave way off the screen.
    void takeAway(QObject *surface)
    {
        auto *window = qobject_cast<QQuickWindow *>(surface);
        if (window && m_leaving.removeOne(surface)) {
            window->hide();
            window->deleteLater();
        }
    }

public:
    // ---- Typing into the pie (ContextPieSearch.qml, rules 2.44 to 2.48) ----
    /// Typing into a pie searches unless turned off: the shell's shared key,
    /// ticktockrc [Home] TypeToSearch (default on), read at each key.
    Q_INVOKABLE bool typeToSearch() const
    {
        const KSharedConfig::Ptr config = KSharedConfig::openConfig(u"ticktockrc"_s);
        config->reparseConfiguration();
        return config->group(u"Home"_s).readEntry("TypeToSearch", true);
    }
    /// The chip: the pie's hub, its root's label.
    Q_INVOKABLE QString targetLabel() const
    {
        return QJsonDocument::fromJson(m_document.toUtf8()).object().value(u"menu"_s).toObject().value(u"label"_s).toString();
    }
    /// What the target is called in the search's slice line ("Slice of this
    /// file's pie", plate p. 62): by the root's id; empty for a generic menu.
    Q_INVOKABLE QString targetNoun() const
    {
        const QString id = QJsonDocument::fromJson(m_document.toUtf8()).object().value(u"menu"_s).toObject().value(u"id"_s).toString();
        static const QHash<QString, QString> nouns{{u"file"_s, u"file"_s},   {u"folder"_s, u"folder"_s}, {u"window"_s, u"window"_s},
                                                    {u"link"_s, u"link"_s},   {u"image"_s, u"image"_s},   {u"app"_s, u"app"_s},
                                                    {u"text"_s, u"text"_s},   {u"game"_s, u"game"_s},     {u"menubar"_s, u"menu bar"_s}};
        return nouns.value(id);
    }
    /// The open pie's menu document, for the search to list its actions.
    /// Each action once: an entry in More that is on the pie too is left out.
    Q_INVOKABLE QString menuDocumentText() const
    {
        QJsonObject document = QJsonDocument::fromJson(m_document.toUtf8()).object();
        document[u"menu"_s] = withoutRepeats(document.value(u"menu"_s).toObject());
        return QString::fromUtf8(QJsonDocument(document).toJson(QJsonDocument::Compact));
    }
    /// Where else the open pie has the switch at `path`: an entry of a long
    /// menu is on the pie and in More (rule 2.21), and both show one state.
    Q_INVOKABLE QVariantList sameSwitches(const QStringList &path, const QVariantMap &args) const
    {
        QVariantList out;
        const QList<QStringList> paths = switchesOf(m_document, args);
        for (const QStringList &p : paths) {
            if (p != path) {
                out << QVariant(p);
            }
        }
        return out;
    }
    /// The files the pie is for (the file pie from ShowFileActions), else
    /// none: the search's "Open with" group.
    Q_INVOKABLE QStringList targetUrls() const
    {
        return m_targetUrls;
    }
    /// One of the target's own actions, chosen in the search: run as if
    /// chosen in the pie, and the pie closes.
    Q_INVOKABLE void runFromSearch(const QVariant &path, const QString &actionType, const QVariantMap &args)
    {
        run(path, actionType, args, false, false);
        Dismiss();
    }
    /// "Open with" an app from the search: `app` is a desktop file name
    /// without ".desktop".
    Q_INVOKABLE void openWith(const QString &app, const QStringList &urls)
    {
        const KService::Ptr service = KService::serviceByDesktopName(app);
        if (!service) {
            qWarning("tick-tock-context-pies: open with %s: no such app", qPrintable(app));
            return;
        }
        QList<QUrl> list;
        for (const QString &u : urls) {
            list << QUrl(u);
        }
        auto *job = new KIO::ApplicationLauncherJob(service);
        job->setUrls(list);
        job->start();
        Dismiss();
    }
    /// The text-selection pie's Search (Look up): tick-tock-home-search's
    /// org.ticktock.Home Search(s text, i x, i y) opens the home pie at the
    /// pie's hub with the search overlay and `text` typed in.
    void searchFor(const QString &text)
    {
        const QString service = u"org.ticktock.Home"_s;
        QDBusConnectionInterface *bus = QDBusConnection::sessionBus().interface();
        if (text.isEmpty() || !bus || !bus->isServiceRegistered(service)) {
            qInfo("tick-tock-context-pies: Search: no text, or no home pie (%s) on the bus", qPrintable(service));
            return;
        }
        const QStringList at = pieCenter().split(u',');
        QDBusMessage m = QDBusMessage::createMethodCall(service, u"/Home"_s, service, u"Search"_s);
        m << text << (at.size() == 2 ? at[0].toInt() : 0) << (at.size() == 2 ? at[1].toInt() : 0);
        QDBusConnection::sessionBus().asyncCall(m);
    }
    /// The text pie's Show keyboard and Hide keyboard (textpie.h). KWin
    /// shows the keyboard for the window that has the keyboard focus as it
    /// is asked, and the pie has it until its surface is gone: only then the
    /// keyboard comes up for the app's field (onscreenkeyboard.h).
    void showKeyboard(bool show)
    {
        if (!show) {
            m_keyboard->hide();
            return;
        }
        afterKeyboardLeft([keyboard = m_keyboard] {
            qInfo("tick-tock-context-pies: the on-screen keyboard, for the app's field");
            keyboard->show();
        });
    }
    /// Runs `run` once the pie the choice was made in no longer has the
    /// keyboard, and KWin has moved it on (keyboardhandover.h).
    void afterKeyboardLeft(std::function<void()> run)
    {
        if (m_window) {
            m_handover->then(std::move(run));
        } else {
            run();
        }
    }
    /// `surface` (a ContextPieSurface) closed its pie: chosen, dismissed, or
    /// dismissed because another pie opened (one pie at a time,
    /// tick-tock-pie-engine docs/one-pie.md). A surface this host already put
    /// away for a newer pie closes late; it changes nothing.
    Q_INVOKABLE void pieClosed(QObject *surface, int reason = -1)
    {
        if (surface != m_window || m_folding) {
            return;
        }
        // An app pie closed with Esc at its top level (CloseReason
        // Cancelled): when the home pie's search opened it from a row, the
        // search comes back with its query (home-search#80, live walk
        // LW-56). Home answers false, and nothing opens, otherwise.
        if (reason == 1 && m_appPie) {
            QDBusConnectionInterface *bus = QDBusConnection::sessionBus().interface();
            if (bus && bus->isServiceRegistered(u"org.ticktock.Home"_s)) {
                QDBusConnection::sessionBus().asyncCall(
                    QDBusMessage::createMethodCall(u"org.ticktock.Home"_s, u"/Home"_s, u"org.ticktock.Home"_s, u"ReturnToSearch"_s));
            }
        }
        // What the close means is settled at once; the surface stays up for
        // the look's close motion, taking no more input. KWin leaves the
        // keyboard on it until it is gone, although the surface asks for
        // none here (keyboardhandover.h).
        settleClosed();
        m_folding = true;
        LayerShellQt::Window::get(m_window)->setKeyboardInteractivity(LayerShellQt::Window::KeyboardInteractivityNone);
        m_window->setFlag(Qt::WindowTransparentForInput, true);
    }
    /// The close motion has played (PieView.closeFinished).
    Q_INVOKABLE void pieFolded(QObject *surface)
    {
        if (surface == m_window && m_folding) {
            destroySurface();
        } else if (surface != m_awaitsHome) {
            takeAway(surface); // a pie that gave way to another has folded
        } // else its empty disc stays until home is seen (askHome)
    }
    /// A pie still open gives way to the one about to open in its place:
    /// its app hears "closed" as for any dismissal, it folds its slices into
    /// the hub (CloseReason Swap, 90 ms) with no more input, and its surface
    /// goes once the fold has played, while the new pie opens over it with
    /// no bloom (motion studies, "Home and context swap in place"; audit
    /// F-04). False when there is no open pie to swap, or the engine has no
    /// swapOut (an older one): the caller closes it at once as before.
    bool swapOutSurface()
    {
        QObject *pie = pieController();
        if (!m_window || m_folding || !pie || !pie->property("open").toBool() || pie->metaObject()->indexOfMethod("swapOut()") < 0) {
            return false;
        }
        settleClosed();
        LayerShellQt::Window::get(m_window)->setKeyboardInteractivity(LayerShellQt::Window::KeyboardInteractivityNone);
        m_window->setFlag(Qt::WindowTransparentForInput, true);
        m_leaving.append(m_window);
        QQuickWindow *leaving = m_window;
        m_window = nullptr; // pieClosed from it changes nothing now
        QMetaObject::invokeMethod(pie, "swapOut");
        // A look that plays no fold still says so (closeFinished); should it
        // never come, the surface goes after the longest close a look may take.
        QTimer::singleShot(2500, this, [this, guard = QPointer<QQuickWindow>(leaving)] {
            if (guard && m_leaving.removeOne(guard.data())) {
                guard->hide();
                guard->deleteLater();
            }
        });
        return true;
    }
    /// Puts the open surface away and releases its keyboard (the layer
    /// surface's exclusive keyboard goes with it). Never reopens anything.
    void closeSurface()
    {
        if (!m_folding) {
            settleClosed();
        }
        destroySurface();
    }
    void destroySurface()
    {
        m_folding = false;
        if (m_window) {
            m_window->hide();
            m_window->deleteLater();
            m_window = nullptr;
            m_handover->surfaceGone();
        }
        // The file actions stay until the next opening: a chosen QAction may
        // still be starting its app.
    }
    void settleClosed()
    {
        // DBusMenu: a menu closed without a choice is "closed" on its root, so
        // an app waiting in QMenu::exec() (the Qt bridge) returns.
        if (!m_chose && !m_menuService.isEmpty()) {
            if (m_goingHome) {
                m_held = {m_menuService, m_menuPath}; // until home is done
            } else {
                sendClosed(m_menuService, m_menuPath);
            }
        }
        if (m_chose) {
            m_last.reset();
        }
        m_goingHome = false;
        if (m_watched && m_watched->open && m_watched->path == m_menuPath) {
            m_watched.reset();
        }
        m_menuService.clear();
    }

private:
    /// What the pie was before its hub led home.
    struct Last {
        QString document, zoomKey;
        QStringList targetUrls;
        QString menuService, menuPath; ///< An app's menu, kept open for it.
        bool list = false;
        TranslateOptions options; ///< To follow that menu again (Watched).
        SourceMenu opened; ///< Empty: it was not followed.
    };
    static void sendClosed(const QString &service, const QString &path)
    {
        QDBusMessage event = QDBusMessage::createMethodCall(service, path, u"com.canonical.dbusmenu"_s, u"Event"_s);
        event << 0 << u"closed"_s << QVariant::fromValue(QDBusVariant(0)) << uint(QDateTime::currentSecsSinceEpoch());
        QDBusConnection::sessionBus().asyncCall(event);
    }
    /// Home is done without coming back: the held app menu hears "closed".
    void releaseHeld()
    {
        if (m_held) {
            sendClosed(m_held->first, m_held->second);
            m_held.reset();
            m_last.reset(); // its menu is gone
        }
    }
    /// The last pie's target is still there: its files, its app's menu.
    static bool targetThere(const Last &last)
    {
        for (const QString &u : last.targetUrls) {
            const QUrl url(u);
            if (url.isLocalFile() && !QFileInfo::exists(url.toLocalFile())) {
                return false;
            }
        }
        QDBusConnectionInterface *bus = QDBusConnection::sessionBus().interface();
        return last.menuService.isEmpty() || (bus && bus->isServiceRegistered(last.menuService));
    }

public Q_SLOTS:
    /// For the end-to-end tests only, and only when TICKTOCK_TEST_CRASH is set
    /// in the host's environment: a real fault (a write through a null
    /// pointer), a moment after the call returns. A signal sent with `kill`
    /// is not one: without DrKonqi, KCrash's handler returns and the run lives on.
    Q_SCRIPTABLE void CrashForTest()
    {
        if (qEnvironmentVariableIsEmpty("TICKTOCK_TEST_CRASH")) {
            return;
        }
        QTimer::singleShot(50, this, [] {
            volatile int *p = nullptr;
            *p = 1;
        });
    }

    /// The home pie's "← <target>": the context pie its hub left, again, at
    /// (x, y), at its top level. False when there is none, or its target is
    /// gone (a deleted file, an app that quit).
    Q_SCRIPTABLE bool ReopenLast(int x, int y)
    {
        if (!m_last) {
            return false;
        }
        const Last last = *m_last;
        if (!targetThere(last)) {
            releaseHeld();
            m_last.reset();
            return false;
        }
        m_held.reset(); // the menu stays open: it is this pie's again
        m_nextTargetUrls = last.targetUrls;
        const bool ok = openDocument(last.document, x, y, last.zoomKey, std::nullopt, last.list);
        if (ok) {
            m_menuService = last.menuService;
            m_menuPath = last.menuPath;
            if (!last.opened.items.empty()) {
                watchMenu(last.menuService, last.menuPath);
                follow(last.opened, last.options);
                m_watched->watch->menuChanged(); // what changed while home was open
            }
        } else if (!last.menuService.isEmpty()) {
            sendClosed(last.menuService, last.menuPath);
        }
        return ok;
    }

    Q_SCRIPTABLE bool ShowMenu(const QString &service, const QString &path, const QString &app, const QString &title, const QString &targetKind, int x, int y)
    {
        watchMenu(service, path);
        const auto node = fetchDBusMenu(service, path);
        if (!node) {
            m_watched.reset();
            return false;
        }
        SourceMenu m = dbusMenuSource(*node, service, path);
        m.title = title.toStdString();
        TranslateOptions o;
        o.app = (app.isEmpty() ? service : app).toStdString();
        o.targetKind = (targetKind.isEmpty() ? u"menu"_s : targetKind).toStdString();
        if (m.items.empty()) {
            m_watched.reset();
            return false;
        }
        // The themed classic list instead of the pie (rule 2.41): the caller
        // asks for it on the root, x-ticktock-form "list" (the Qt bridge, for
        // a right-click with Shift held), or the settings name this app or
        // ask for it everywhere (ticktockrc [ContextMenus], decision 45/18).
        const bool asked = node->properties.value(u"x-ticktock-form"_s).toString() == u"list"_s;
        const bool list = opensAsClassicList(classicListSettings(), app.toStdString(), asked);
        if ((x < 0 || y < 0) && calledFromDBus()) {
            // At the pointer, which the caller cannot know (an app on
            // Wayland): KWin tells, through a short script. The reply waits
            // for it (a delayed D-Bus reply), so it says whether the pie
            // really opened, and the caller (the Qt bridge) shows the app's
            // own menu when it did not.
            //
            // Opened from the keyboard (rule 2.18: the Menu key or Shift+F10
            // at the focused item or text caret), the bridge sends that
            // item's rectangle in its window (x-ticktock-anchor); KWin tells
            // where the caller's window is, and the pie opens on the item.
            setDelayedReply(true);
            //
            // The selected item the menu is for (x-ticktock-target), placed
            // the same way, is what a file pie's hollow ring goes around
            // (rule 2.32).
            Pending pending{m, o, service, path, message(), ++m_pendingSerial, std::nullopt, std::nullopt, 0, list, asked};
            pending.anchor = rectProperty(node->properties, u"x-ticktock-anchor"_s);
            pending.target = rectProperty(node->properties, u"x-ticktock-target"_s);
            // The right-press that asked for it is still down: what it does
            // comes with Stroke(), maybe before the pie is open.
            m_stroke.reset();
            const QStringList held = node->properties.value(u"x-ticktock-held"_s).toString().split(u',');
            if (held.size() == 2) {
                m_stroke = HeldStroke{service, path, QPoint(held.at(0).toInt(), held.at(1).toInt()), {}, {}, {}, false, false, false, false};
            }
            if (QDBusConnectionInterface *bus = QDBusConnection::sessionBus().interface()) {
                pending.pid = bus->servicePid(service).value();
            }
            // A menu still waiting for the pointer gives way to this one (one
            // pie at a time); its caller hears "not opened" now instead of
            // waiting out its timeout (audit F-07).
            if (m_pending) {
                QDBusConnection::sessionBus().send(m_pending->call.createReply(false));
                contextAnswered(m_pending->pid, false);
            }
            m_pending = pending;
            askPointer(pending.pid);
            return false; // not sent: the delayed reply is
        }
        if (x < 0 || y < 0) {
            const QPoint c = QGuiApplication::primaryScreen()->geometry().center();
            x = c.x();
            y = c.y();
        }
        m_listForm = list;
        m_listHeld = asked;
        const bool ok = openMenu(m, o, service, path, x, y);
        m_listForm = false;
        m_listHeld = false;
        if (m_context) {
            if (QDBusConnectionInterface *bus = QDBusConnection::sessionBus().interface()) {
                contextAnswered(bus->servicePid(service).value(), ok);
            }
        }
        return ok;
    }

    /// The Context slice (rule 1.5; tick-tock-home-search calls it): the
    /// context pie of what is at (x, y), the window's item under the pointer,
    /// or the focused item when `input` is "keyboard". KWin says which window
    /// is there (a short script; ContextWindowIs is its callback); the Qt
    /// bridge in that app gets a context menu event there, in the app's own
    /// process: no synthetic input. The app's menu then comes as ShowMenu
    /// and opens as usual. Over a window with no readable menu there (an app
    /// without the bridge, GTK or Electron; no menu within contextTimeoutMs),
    /// that window's pie opens instead, the one its title bar gives, so the
    /// slice never does nothing (RC report, 2026-12-13). A delayed reply:
    /// true once a pie opened, false over no window at all.
    Q_SCRIPTABLE bool ShowContextAt(int x, int y, const QString &input)
    {
        if (m_context) {
            QDBusConnection::sessionBus().send(m_context->call.createReply(false));
        }
        setDelayedReply(true);
        m_context = ContextAsk{message(), ++m_contextSerial, QPoint(x, y), input, 0, QString(), QVariantMap(), false};
        const bool keyboard = input == u"keyboard"_s;
        // Tick-Tock's own windows (the home pie's, which may still be up as
        // it hands over, the Timepiece's) are never what the Context slice
        // is for: look past them, by app id (audit LW-02).
        runKWinScript(contextScriptName,
                      "var p = {x: " + QByteArray::number(x) + ", y: " + QByteArray::number(y) + "}, found = null;\n"
                      "function ours(w) { const c = String(w.resourceClass || \"\"); return c.startsWith(\"org.ticktock.\") || c.startsWith(\"tick-tock-\"); }\n"
                      "function usable(w) { return !w.deleted && !w.minimized && (w.normalWindow || w.dialog) && !ours(w); }\n"
                      "const order = workspace.stackingOrder;\n"
                      + (keyboard ? QByteArray("if (workspace.activeWindow && usable(workspace.activeWindow)) { found = workspace.activeWindow; }\n"
                                               "for (let i = order.length - 1; i >= 0 && !found; --i) { if (usable(order[i])) { found = order[i]; } }\n")
                                  : QByteArray("for (let i = order.length - 1; i >= 0 && !found; --i) {\n"
                                               "    const w = order[i];\n"
                                               "    if (!usable(w)) { continue; }\n"
                                               "    const g = w.frameGeometry;\n"
                                               "    if (p.x >= g.x && p.x < g.x + g.width && p.y >= g.y && p.y < g.y + g.height) { found = w; }\n"
                                               "}\n"))
                          + "if (!found) {\n"
                            "    callDBus(\"org.ticktock.ContextPies\", \"/ContextPies\", \"org.ticktock.ContextPies\", \"ContextWindowIs\", \"\", \"\", \"\", \"\");\n"
                            "} else {\n"
                            // The window pie's state, as src/kwinscript sends it with ContextTrigger.
                            "    const w = found, c = w.frameGeometry;\n"
                            "    const others = workspace.screens.filter(function (s) { const g = s.geometry, x = c.x + c.width / 2, y = c.y + c.height / 2;\n"
                            "        return !(x >= g.x && x < g.x + g.width && y >= g.y && y < g.y + g.height); }).map(function (s) { return s.name; });\n"
                            "    const state = {title: w.caption, app: w.resourceClass, appId: w.desktopFileName, maximized: w.maximizeMode === 3,\n"
                            "        canMaximize: w.maximizable, fullscreen: w.fullScreen, canFullscreen: w.fullScreenable, noBorder: w.noBorder,\n"
                            "        keepBelow: w.keepBelow, keepOnTop: w.keepAbove, canTile: w.resizeable, canClose: w.closeable,\n"
                            "        canMinimize: w.minimizable, onAllDesktops: w.onAllDesktops,\n"
                            "        desktops: workspace.desktops.map(function (d) { return d.id + \"\\t\" + d.name; }),\n"
                            "        currentDesktop: w.desktops.length > 0 ? w.desktops[0].id : \"\", otherScreens: others};\n"
                            "    callDBus(\"org.ticktock.ContextPies\", \"/ContextPies\", \"org.ticktock.ContextPies\", \"ContextWindowIs\",\n"
                            "             String(w.pid), String(w.clientGeometry.x), String(w.clientGeometry.y), w.caption, w.internalId.toString(), state);\n"
                            "}\n");
        QTimer::singleShot(contextTimeoutMs, this, [this, serial = m_contextSerial] {
            if (m_context && m_context->serial == serial) {
                qInfo("tick-tock-context-pies: no context menu came in time");
                contextFallback();
            }
        });
        return false; // not sent: the delayed reply is
    }
    /// The window at the Context slice's point, from ShowContextAt's script:
    /// its process, its client area's top left and its caption ("" when
    /// there is none).
    Q_SCRIPTABLE void ContextWindowIs(const QString &pid, const QString &clientX, const QString &clientY, const QString &caption)
    {
        ContextWindowIs(pid, clientX, clientY, caption, QString(), QVariantMap());
    }
    /// The same with the window's KWin id and its window pie state, for the
    /// window pie when the app gives no menu there.
    Q_SCRIPTABLE void ContextWindowIs(const QString &pid, const QString &clientX, const QString &clientY, const QString &caption, const QString &window,
                                      const QVariantMap &state)
    {
        unloadKWinScript(contextScriptName);
        if (!m_context) {
            return;
        }
        if (pid.isEmpty()) {
            qInfo("tick-tock-context-pies: Context: no window there");
            contextAnswered(0, false, true);
            return;
        }
        m_context->pid = pid.toUInt();
        m_context->window = window;
        m_context->windowState = state;
        // The bridge in that app (src/qtbridge/contextservice.h).
        const QString bridge = u"org.ticktock.QtBridge.pid%1"_s.arg(pid);
        QDBusConnectionInterface *bus = QDBusConnection::sessionBus().interface();
        if (!bus || !bus->isServiceRegistered(bridge)) {
            qInfo("tick-tock-context-pies: Context: the window's app has no Qt bridge");
            contextFallback();
            return;
        }
        const QPoint local = m_context->at - QPoint(qRound(clientX.toDouble()), qRound(clientY.toDouble()));
        QDBusMessage m = QDBusMessage::createMethodCall(bridge, u"/QtBridge"_s, u"org.ticktock.QtBridge"_s, u"ShowContextMenu"_s);
        m << caption << local.x() << local.y() << m_context->input;
        auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(m, contextTimeoutMs), this);
        connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, serial = m_context->serial](QDBusPendingCallWatcher *call) {
            const QDBusPendingReply<bool> reply = *call;
            call->deleteLater();
            if (m_context && m_context->serial == serial && !(reply.isValid() && reply.value())) {
                contextFallback();
            }
        });
    }

    /// The pointer, from the script askPointer() loads into KWin.
    /// The right-press that opened the menu exported at `path` (which had
    /// x-ticktock-held) is at (x, y) in its window; `moved` once it has gone
    /// further than a click shakes; `released`: let go there. From the Qt
    /// bridge, since the app gets the press's events (rule 2.17, one stroke).
    /// From the caller of ExpectStroke() the same, in the whole desktop's
    /// coordinates.
    Q_SCRIPTABLE void Stroke(const QString &path, int x, int y, bool moved, bool released)
    {
        if (m_expected && m_expected->path == path && calledFromDBus() && message().service() == m_expected->service) {
            m_expected->at = QPoint(x, y); // the pie gets it once it is open
            m_expected->moved = moved;
            m_expected->released = released;
            return;
        }
        if (!m_stroke || m_stroke->path != path || (calledFromDBus() && message().service() != m_stroke->service)) {
            return;
        }
        m_stroke->at = QPoint(x, y);
        m_stroke->moved = moved;
        m_stroke->released = released;
        if (m_stroke->window) {
            passStroke();
        }
    }
    /// The pie this caller asks for next (ShowLauncherActions,
    /// ShowFileActionsAround, ShowAppActions or ShowFileActions) is summoned by
    /// a press at (x, y), on the whole desktop, that is still down: a finger
    /// held on an app icon or a file on the Table, whose window keeps the touch
    /// (rules 2.17 and 2.18). `path` names the stroke. Forgotten when that pie
    /// does not come within expectedStrokeMs, when another one opens first, or
    /// when the caller goes.
    Q_SCRIPTABLE void ExpectStroke(const QString &path, int x, int y)
    {
        if (!calledFromDBus()) {
            return;
        }
        const QString service = message().service();
        m_strokeCaller->setWatchedServices({service});
        m_expected = HeldStroke{service, path, QPoint(x, y), {}, {}, {}, false, false, false, false};
        m_expectedLimit.start();
    }
    /// That stroke ends and chooses nothing (a second finger, a lost touch):
    /// the pie stays open, or goes with `close` (it was no hold after all).
    Q_SCRIPTABLE void CancelStroke(const QString &path, bool close)
    {
        if (!calledFromDBus()) {
            return;
        }
        const QString service = message().service();
        if (m_expected && m_expected->path == path && m_expected->service == service) {
            cancelExpected(close);
        } else if (m_stroke && m_stroke->window && m_stroke->path == path && m_stroke->service == service) {
            endStroke(close);
        }
    }
    /// The pie about to open is summoned by a finger still on a title bar
    /// (WindowPieService): `path` names the stroke, `at` is where it pressed.
    void expectStroke(const QString &path, QPoint at)
    {
        m_stroke = HeldStroke{QString(), path, at, {}, {}, {}, false, false, false, false};
    }
    /// The finger of expectStroke() is at `at`, a point on the whole desktop,
    /// as Stroke(). Also before the pie is open: it gets it once it is.
    void touchStroke(const QString &path, QPoint at, bool moved, bool released)
    {
        if (!m_stroke || !m_stroke->service.isEmpty() || m_stroke->path != path) {
            return;
        }
        m_stroke->at = at;
        m_stroke->moved = m_stroke->moved || moved;
        m_stroke->released = released;
        if (m_stroke->window) {
            passStroke();
        }
    }
    /// It ends and chooses nothing (a second finger, a lost touch): the pie
    /// stays open, or goes with `close`.
    void cancelStroke(const QString &path, bool close)
    {
        if (!m_stroke || !m_stroke->service.isEmpty() || m_stroke->path != path) {
            return;
        }
        if (!m_stroke->window && close) {
            m_stroke->undone = true; // the pie is not open yet, and stays away
            return;
        }
        endStroke(close);
    }
    /// The stroke going on ends, whoever's it is, and chooses nothing.
    void endStroke(bool close)
    {
        QObject *pie = m_stroke->window && m_stroke->pie == m_window ? contextPie() : nullptr;
        m_stroke.reset();
        if (pie) {
            QMetaObject::invokeMethod(pie, close ? "dismiss" : "strokeEnds");
        }
    }
    /// The input that asks for the next pie, by the matrix's name or
    /// "touch": it opens in that row's mode.
    void setSummonInput(const QString &input)
    {
        m_summonInput = input;
    }
    /// openDocument() for the pie the stroke `path` summons. The stroke may
    /// have gone on, ended or been cancelled since it was expected.
    bool openForStroke(const QString &path, const QString &document, QPoint at, const QString &zoomKey)
    {
        const bool mine = m_stroke && m_stroke->service.isEmpty() && m_stroke->path == path;
        if (mine && m_stroke->undone) {
            m_stroke.reset();
            return false;
        }
        const bool stroke = mine && !(m_stroke->released && !m_stroke->moved);
        m_summonHeld = stroke;
        m_summonInput = u"touch-screen"_s; // only a finger holds a title bar
        const bool ok = openDocument(document, at.x(), at.y(), zoomKey, std::nullopt, false, stroke);
        m_summonHeld = false;
        if (ok) {
            // As from a key: the mouse, left alone somewhere, aims nothing.
            QMetaObject::invokeMethod(contextPie(), "openedByKey");
        }
        if (stroke && ok) {
            m_stroke->window = QPoint(0, 0); // its points are the desktop's
            m_stroke->pie = m_window;
            if (m_stroke->at) {
                passStroke();
            }
        } else if (mine) {
            m_stroke.reset();
        }
        return ok;
    }
    Q_SCRIPTABLE void PointerIs(const QString &x, const QString &y)
    {
        openPending(QPoint(qRound(x.toDouble()), qRound(y.toDouble())), std::nullopt);
    }
    /// The pointer and where the caller's window's client area is ("" when
    /// KWin found no window of the caller's process), from the same script.
    Q_SCRIPTABLE void PlaceIs(const QString &x, const QString &y, const QString &windowX, const QString &windowY)
    {
        std::optional<QPoint> window;
        if (!windowX.isEmpty() && !windowY.isEmpty()) {
            window = QPoint(qRound(windowX.toDouble()), qRound(windowY.toDouble()));
        }
        openPending(QPoint(qRound(x.toDouble()), qRound(y.toDouble())), window);
    }

    /// The menu-bar pie (rule 2.36): the menu bar `window` exports over the
    /// appmenu protocol, at (x, y), one slice per top-level menu, each
    /// opening as a node. `window` is KWin's internalId (the uuid, braces
    /// optional); an id no window has means the active window. False when
    /// the window exports no menu bar. Called by the input layer's Alt-tap
    /// (PLACEHOLDER interface, proposed to tick-tock-input, docs/status.md).
    Q_SCRIPTABLE bool ShowMenuBar(const QString &window, int x, int y)
    {
        // Alt tapped alone over an open pie (this host's or any other
        // Tick-Tock pie's, which owns org.ticktock.ActivePie while open)
        // belongs to that pie, not to the window under it (audit IN-6).
        if (QDBusConnectionInterface *bus = QDBusConnection::sessionBus().interface()) {
            if (bus->isServiceRegistered(u"org.ticktock.ActivePie"_s)) {
                qInfo("tick-tock-context-pies: no menu-bar pie while a pie is open");
                return false;
            }
        }
        const std::optional<AppMenu> bar = appMenuOf(window);
        if (!bar) {
            qInfo("tick-tock-context-pies: no menu bar for window %s", qPrintable(window));
            return false;
        }
        const auto node = fetchDBusMenu(bar->service, bar->path);
        if (!node) {
            return false;
        }
        SourceMenu m = dbusMenuSource(*node, bar->service, bar->path);
        if (m.items.empty()) {
            return false;
        }
        m.title = bar->title.toStdString();
        TranslateOptions o;
        o.app = (bar->app.isEmpty() ? bar->service : bar->app).toStdString();
        o.targetKind = "menubar";
        m_listForm = opensAsClassicList(classicListSettings(), o.app);
        const bool ok = openMenu(m, o, bar->service, bar->path, x, y);
        m_listForm = false;
        return ok;
    }

    Q_SCRIPTABLE bool ShowTrayMenu(const QString &service, const QString &path, int x, int y)
    {
        const auto item = readTrayItem(service, path);
        if (!item) {
            return false;
        }
        watchMenu(service, item->menuPath);
        const auto node = fetchDBusMenu(service, item->menuPath);
        if (!node) {
            m_watched.reset();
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
        const bool ok = openMenu(m, o, service, item->menuPath, x, y);
        if (!ok) {
            m_watched.reset();
        }
        return ok;
    }

    /// The app-icon pie (atlas p. 70, decisions.md 21) for the app whose
    /// desktop file id is `app` (".desktop" optional), from its desktop entry
    /// (KService): Open and its jump list, Info, and what the session offers
    /// (Discover: Version and source, Uninstall…; KMenuEdit: Edit
    /// application…). False when no such app is installed.
    Q_SCRIPTABLE bool ShowAppActions(const QString &app, int x, int y)
    {
        return openExpected([&] {
            return openAppActions(app, x, y, {});
        });
    }

    /// The same for a launcher on the Table (agreed with tick-tock-table):
    /// More also holds "Widget actions", which asks the Table for the
    /// launcher's widget pie with `app` unchanged.
    Q_SCRIPTABLE bool ShowLauncherActions(const QString &app, int x, int y)
    {
        return openExpected([&] {
            return openAppActions(app, x, y, app);
        });
    }

private:
    /// The expected stroke is over before its pie is open. While that pie is
    /// opening, it opens as for a press let go in place, or not at all with
    /// `close`.
    void cancelExpected(bool close)
    {
        if (!m_expectedOpens) {
            m_expected.reset();
            return;
        }
        m_expected->undone = close;
        m_expected->moved = false;
        m_expected->released = true;
    }
    /// Opens the pie a D-Bus caller asks for with `open`: held when that
    /// caller said that a press still down summons it (ExpectStroke).
    template<typename Open>
    bool openExpected(Open open)
    {
        if (!m_expected || m_expectedOpens || !calledFromDBus() || m_expected->service != message().service()) {
            return open();
        }
        m_expectedLimit.stop();
        const QString service = m_expected->service, path = m_expected->path;
        const bool held = !(m_expected->released && !m_expected->moved);
        m_expectedOpens = true;
        m_summonHeld = held;
        // Only a finger's press is still down when the pie is asked for: the
        // mouse's pie opens as it is let go (docs/dbus-api.md).
        m_summonInput = u"touch-screen"_s;
        const bool ok = open();
        m_summonInput.clear(); // open() may have opened nothing
        m_summonHeld = false;
        m_expectedOpens = false;
        // A file's pie may run events as it is built (KIO's plugins): the
        // stroke may have gone on, ended or given way to a newer one meanwhile.
        if (!m_expected || m_expected->service != service || m_expected->path != path) {
            if (ok && held) {
                QMetaObject::invokeMethod(contextPie(), "strokeEnds");
            }
            return ok;
        }
        HeldStroke stroke = *std::exchange(m_expected, std::nullopt);
        if (!ok) {
            return false;
        }
        QObject *pie = contextPie();
        if (stroke.undone) {
            QMetaObject::invokeMethod(pie, "dismiss");
            return true;
        }
        // As from a key: the mouse, left alone somewhere, aims nothing.
        QMetaObject::invokeMethod(pie, "openedByKey");
        if (!held) {
            return true;
        }
        stroke.window = QPoint(0, 0); // its points are the desktop's
        stroke.pie = m_window;
        m_stroke = stroke;
        new SecondFinger(m_window, [this, window = m_window] {
            if (!m_stroke || m_stroke->pie != window) {
                return false;
            }
            endStroke(false);
            return true;
        });
        if (m_stroke->at || m_stroke->released) {
            passStroke(); // it went on, or was let go, while the pie opened
        }
        // Gone before it was watched: no word of it comes any more.
        QDBusConnectionInterface *bus = QDBusConnection::sessionBus().interface();
        if (m_stroke && bus && !bus->isServiceRegistered(service)) {
            endStroke(false);
        }
        return true;
    }

    bool openAppActions(const QString &app, int x, int y, const QString &launcher)
    {
        QString id = app;
        if (id.endsWith(u".desktop"_s)) {
            id.chop(8);
        }
        const KService::Ptr service = KService::serviceByDesktopName(id);
        if (!service) {
            qInfo("tick-tock-context-pies: no app %s", qPrintable(app));
            return false;
        }
        AppTarget t;
        t.desktopId = id.toStdString();
        t.launcher = launcher.toStdString();
        t.name = service->name().toStdString();
        t.description = service->genericName().toStdString();
        t.icon = service->icon().toStdString();
        const QList<KServiceAction> actions = service->actions();
        for (const KServiceAction &a : actions) {
            if (!a.noDisplay()) {
                t.actions.push_back({a.name().toStdString(), a.text().toStdString(), a.icon().toStdString()});
            }
        }
        // Pin: Add to Table while the Table offers it (tick-tock-table's
        // AddLauncher on plasmashell). PLACEHOLDER: Add to Favorites waits
        // on home-search's favorites calls (docs/status.md, Interface needs).
        t.canAddToTable = tableTakesLaunchers();
        const bool discover = KService::serviceByDesktopName(u"org.kde.discover"_s) != nullptr;
        t.canVersionSource = discover;
        t.canUninstall = discover;
        t.canEdit = KService::serviceByDesktopName(u"org.kde.kmenuedit"_s) != nullptr;
        const bool ok = openDocument(arrangedDocument(appIconPie(t), zoomkeys::App), x, y, QLatin1String(zoomkeys::App), std::nullopt, false, m_summonHeld);
        m_appPie = ok;
        return ok;
    }

public Q_SLOTS:

    Q_SCRIPTABLE bool ShowFileActions(const QStringList &urls, int x, int y)
    {
        return openExpected([&] {
            return openFileActions(urls, x, y, std::nullopt);
        });
    }
    /// The same, for files whose icon is at (x, y, w, h) on screen (the
    /// Table's folder card, agreed with tick-tock-table): a hollow ring
    /// around the icon when it is at most 200 px each way (rule 2.32;
    /// decision 35), else the full pie at its middle.
    Q_SCRIPTABLE bool ShowFileActionsAround(const QStringList &urls, int x, int y, int w, int h)
    {
        const QRect icon(x, y, w, h);
        return openExpected([&] {
            return openFileActions(urls, x + w / 2, y + h / 2, icon);
        });
    }

private:
    bool openFileActions(const QStringList &urls, int x, int y, std::optional<QRect> icon)
    {
        // Only the files that are there to name: an empty list, or only
        // empty or invalid URLs, opens nothing (it crashed the host, audit F-01).
        const QList<QUrl> list = fileTargetUrls(urls);
        if (list.isEmpty()) {
            qInfo("tick-tock-context-pies: ShowFileActions: no valid URL among %lld; no pie", qint64(urls.size()));
            return false;
        }
        auto files = std::make_unique<FileActions>(list);
        // The file or folder pie as eight categories (docs/decisions.md 3),
        // with KFileItemActions' own actions sorted into them.
        const SourceMenu own = qmenuSource(files->menu());
        FileTarget t;
        t.title = files->title().toStdString();
        t.description = files->description().toStdString();
        QStringList lines;
        for (const QUrl &u : files->urls()) {
            lines << u.toString();
        }
        t.urls = lines.join(u'\n').toStdString();
        t.folder = files->isFolder();
        t.image = !t.folder && files->targetKind().startsWith(u"image/"_s);
        t.canWrite = files->canWrite();
        // Move to trash only where the trash takes the files: local ones
        // (KIO's trash is for local files). Elsewhere Delete stays (audit F-11).
        t.canTrash = std::all_of(list.begin(), list.end(), [](const QUrl &u) {
            return u.isLocalFile();
        });
        // Delete, for good: where KDE's setting asks for it (Dolphin's
        // Settings, Context Menu, Delete), read anew as that can change.
        const KConfig globals(u"kdeglobals"_s, KConfig::NoGlobals);
        t.showDelete = KConfigGroup(&globals, u"KDE"_s).readEntry("ShowDeleteCommand", false);
        const QMimeData *clip = QGuiApplication::clipboard()->mimeData();
        t.canPaste = clip && clip->hasUrls();
        t.appActions = own.items;
        t.appActionType = own.actionType;
        m_files = std::move(files);
        m_nextTargetUrls = lines; // for typing into the pie: "Open with" (rule 2.48)
        std::optional<QRect> ring;
        if (icon && icon->width() > 0 && icon->height() > 0 && icon->width() <= maxRingContent && icon->height() <= maxRingContent) {
            ring = icon;
        }
        return openDocument(arrangedDocument(filePie(t), zoomKeyFor(t)), x, y, QLatin1String(zoomKeyFor(t)), ring, false, m_summonHeld);
    }

public Q_SLOTS:
    Q_SCRIPTABLE void Dismiss()
    {
        if (m_window) {
            QMetaObject::invokeMethod(m_window->property("contextPie").value<QObject *>(), "dismiss");
        }
    }

    /// A point that aims the slice named `label` in the newest open level ("x,y"), or "",
    /// near its outer rim.
    Q_SCRIPTABLE QString SlicePoint(const QString &label) const
    {
        const QVariantMap l = newestLevel();
        const QVariantList slices = l.value(u"slices"_s).toList();
        // "id:<id>" finds a slice by its id, so tests need not spell labels
        // (ellipses, wording; audit F-20); anything else is a label.
        const bool byId = label.startsWith(u"id:"_s);
        const QString wanted = byId ? label.mid(3) : label;
        for (int i = 0; i < slices.size(); ++i) {
            const QVariantMap sl = slices.at(i).toMap();
            if (sl.value(u"back"_s).toBool() || sl.value(byId ? u"id"_s : u"label"_s).toString() != wanted) {
                continue;
            }
            const double x = l.value(u"x"_s).toDouble(), y = l.value(u"y"_s).toDouble();
            if (l.value(u"form"_s).toInt() == 3) { // a list
                return u"%1,%2"_s.arg(qRound(x + 20) + m_origin.x()).arg(
                    qRound(y + l.value(u"headerHeight"_s).toDouble() + l.value(u"rowHeight"_s).toDouble() * (i + 0.5)) + m_origin.y());
            }
            // In a node chain a point of the sector can sit over a parent's
            // node, which a click would go back to: take a point of the band
            // well clear of every parent level's center.
            const QVariantList all = pieController()->property("levels").toList();
            const double inner = l.value(u"innerRadius"_s).toDouble(), outer = l.value(u"radius"_s).toDouble();
            const double clear = l.value(u"nodeRadius"_s).toDouble() * 2 + 4;
            const double a = qDegreesToRadians(sl.value(u"center"_s).toDouble());
            double r = (inner + outer) / 2;
            for (double t = inner + 6; t <= outer - 6; t += 4) {
                const double px = x + t * std::sin(a), py = y - t * std::cos(a);
                bool ok = true;
                for (int k = 0; k + 1 < all.size(); ++k) {
                    const QVariantMap p = all.at(k).toMap();
                    ok = ok && std::hypot(px - p.value(u"x"_s).toDouble(), py - p.value(u"y"_s).toDouble()) > clear;
                }
                if (ok) {
                    r = t;
                    break;
                }
            }
            return u"%1,%2"_s.arg(qRound(x + r * std::sin(a)) + m_origin.x()).arg(qRound(y - r * std::cos(a)) + m_origin.y());
        }
        return {};
    }

    /// Saves what the pie draws to a PNG file (tests; TICKTOCK_TEST_HOOKS).
    Q_SCRIPTABLE bool Snapshot(const QString &path)
    {
        // It writes wherever it is told: only with the test switch on, and
        // only while a pie is open (audit F-10).
        if (qEnvironmentVariableIsEmpty("TICKTOCK_TEST_HOOKS") || !pieOpen()) {
            return false;
        }
        return m_window && m_window->isVisible() && m_window->grabWindow().save(path);
    }

private:
    /// Where the pointer is, for callers that cannot know (an app on Wayland
    /// does not know where its window is): asked of the KWin plugin
    /// ticktock-titlebar; the middle of the screen when it does not answer.
    bool openMenu(const SourceMenu &menu, const TranslateOptions &options, const QString &service, const QString &path, int x, int y)
    {
        const bool ok = open(menu, options, x, y);
        if (ok) {
            m_menuService = service;
            m_menuPath = path;
            if (m_watched && m_watched->service == service && m_watched->path == path) {
                follow(menu, options);
            }
        }
        return ok;
    }

    /// Hears what `service` changes in its menu from now on: from before it is
    /// read until the pie closes (rule 2.23).
    void watchMenu(const QString &service, const QString &path)
    {
        m_watched.reset();
        m_watched.emplace(Watched{service, path, {}, {}, false, std::make_unique<MenuWatch>(service, path, [this](const DBusMenuNode &menu) {
                                      menuRead(menu);
                                  })});
    }
    /// Its pie is open now, with `menu`: what the app changes goes there, also
    /// what it filled in while the pie opened.
    void follow(const SourceMenu &menu, const TranslateOptions &options)
    {
        m_watched->options = options;
        m_watched->opened = menu;
        m_watched->open = true;
        m_watched->watch->start();
    }
    bool followsMenu() const
    {
        return m_watched && m_watched->open && m_menuPath == m_watched->path && pieOpen();
    }
    /// The app changed the open pie's menu to `node`: the pie gets the slices
    /// that differ.
    void menuRead(const DBusMenuNode &node)
    {
        if (!followsMenu()) {
            return;
        }
        const auto changes = followMenu(m_document, dbusMenuSource(node, m_watched->service, m_watched->path), m_watched->opened, [this](const SourceMenu &menu) {
            return openingFor(menu, m_watched->options, m_list, false).document;
        });
        QList<QStringList> paths;
        for (const auto &change : changes) {
            const bool placed = placeItem(change.path, change.item);
            paths << change.path;
            qInfo().noquote() << "tick-tock-context-pies: the app changed" << change.path.join(u'/') << (placed ? "" : "(not placed)");
        }
        placeAround(paths);
    }
    /// The person flipped the switch that runs `args`: the pie shows it
    /// already, and what the app says next is compared with that.
    void flipped(const QVariantMap &args, bool checked)
    {
        const QList<QStringList> paths = setSwitches(m_document, args, checked);
        m_watched->watch->chosen();
        QTimer::singleShot(0, this, [this, paths, document = m_document] {
            if (followsMenu() && m_document == document) {
                placeAround(paths);
            }
        });
    }
    bool placeItem(const QStringList &path, const QJsonObject &item)
    {
        bool placed = false;
        QMetaObject::invokeMethod(pieController(), "setItem", Q_RETURN_ARG(bool, placed), Q_ARG(QStringList, path),
                                  Q_ARG(QString, QString::fromUtf8(QJsonDocument(item).toJson(QJsonDocument::Compact))));
        return placed;
    }
    void placeAround(const QList<QStringList> &paths)
    {
        const auto submenus = around(m_document, paths);
        for (const auto &submenu : submenus) {
            placeItem(submenu.path, submenu.item);
        }
    }

    /// The window pie's actions (`window.*`, src/core/windowpie.h) are
    /// tick-tock-windows': they go to its `org.ticktock.Windows` RunAction as
    /// one JSON object, the action's type and arguments plus, for a flip
    /// slice, its new state as `checked`. One way: nothing waits for KWin.
    void runWindowAction(const QString &type, const QVariantMap &args, bool flip, bool checked)
    {
        QJsonObject action = QJsonObject::fromVariantMap(args);
        action.insert(u"type"_s, type);
        if (flip) {
            action.insert(u"checked"_s, checked);
        }
        const QString service = u"org.ticktock.Windows"_s;
        QDBusConnectionInterface *bus = QDBusConnection::sessionBus().interface();
        if (!bus || !bus->isServiceRegistered(service)) {
            qWarning().noquote() << "window pie:" << type << "not run: no" << service << "on the session bus";
            return;
        }
        QDBusMessage m = QDBusMessage::createMethodCall(service, u"/Windows"_s, service, u"RunAction"_s);
        m << QString::fromUtf8(QJsonDocument(action).toJson(QJsonDocument::Compact));
        QDBusConnection::sessionBus().asyncCall(m);
    }

    /// The Table takes launchers: plasmashell's /org/ticktock/Table has
    /// AddLauncher (tick-tock-table#46).
    static bool tableTakesLaunchers()
    {
        QDBusMessage m = QDBusMessage::createMethodCall(u"org.kde.plasmashell"_s, u"/org/ticktock/Table"_s, u"org.freedesktop.DBus.Introspectable"_s,
                                                        u"Introspect"_s);
        const QDBusMessage reply = QDBusConnection::sessionBus().call(m, QDBus::Block, 300);
        return reply.type() == QDBusMessage::ReplyMessage && !reply.arguments().isEmpty()
            && reply.arguments().first().toString().contains(u"name=\"AddLauncher\""_s);
    }
    /// The app-icon pie's actions (appiconpie.h); args.app is the app.
    void runAppAction(const QString &type, const QVariantMap &args)
    {
        // The launcher's widget pie is the Table's to open; no app needed.
        if (type == QLatin1String(appactions::WidgetActions)) {
            QDBusMessage m = QDBusMessage::createMethodCall(u"org.kde.plasmashell"_s, u"/org/ticktock/Table"_s, u"org.ticktock.Table"_s,
                                                            u"ShowWidgetPie"_s);
            m << args.value(u"app"_s).toString();
            // After this pie has closed, so the widget pie is the newest.
            QTimer::singleShot(0, this, [m] { QDBusConnection::sessionBus().asyncCall(m); });
            return;
        }
        const KService::Ptr service = KService::serviceByDesktopName(args.value(u"app"_s).toString());
        if (!service) {
            return;
        }
        if (type == QLatin1String(appactions::Open)) {
            (new KIO::ApplicationLauncherJob(service))->start();
        } else if (type == QLatin1String(appactions::Action)) {
            const QString name = args.value(u"action"_s).toString();
            const QList<KServiceAction> actions = service->actions();
            for (const KServiceAction &a : actions) {
                if (a.name() == name) {
                    (new KIO::ApplicationLauncherJob(a))->start();
                    break;
                }
            }
        } else if (type == QLatin1String(appactions::Info)) {
            KPropertiesDialog::showDialog(QUrl::fromLocalFile(service->entryPath()));
        } else if (type == QLatin1String(appactions::VersionSource) || type == QLatin1String(appactions::Uninstall)) {
            // Discover's page for the app: its version and source, and
            // Remove (as Plasma's own "Uninstall or Manage Add-Ons…").
            (new KIO::OpenUrlJob(QUrl(u"appstream://"_s + service->storageId())))->start();
        } else if (type == QLatin1String(appactions::Edit)) {
            auto *job = new KIO::CommandLauncherJob(u"kmenuedit"_s, {service->menuId()});
            job->setDesktopName(u"org.kde.kmenuedit"_s);
            job->start();
        } else if (type == QLatin1String(appactions::AddToTable)) {
            // The Table puts the app's launcher on the Table in use, at its
            // next free place; a launcher it has already stays as it is.
            QDBusMessage m = QDBusMessage::createMethodCall(u"org.kde.plasmashell"_s, u"/org/ticktock/Table"_s, u"org.ticktock.Table"_s, u"AddLauncher"_s);
            m << args.value(u"app"_s).toString();
            QDBusConnection::sessionBus().asyncCall(m);
        } else if (type == QLatin1String(appactions::CopyLauncher)) {
            auto *data = new QMimeData;
            data->setUrls({QUrl::fromLocalFile(service->entryPath())});
            QGuiApplication::clipboard()->setMimeData(data);
        }
    }

    /// The file pie's own actions, run with KIO (as Dolphin runs them):
    /// Open, Open in new window, Move to… and Copy to… (a folder dialog),
    /// Copy, Cut, Paste into, Rename (KIO's rename dialog), Duplicate,
    /// Move to trash, Delete and Properties.
    void runFileAction(const QString &type, const QString &urlLines)
    {
        QList<QUrl> urls;
        for (const QString &u : urlLines.split(u'\n', Qt::SkipEmptyParts)) {
            urls << QUrl(u);
        }
        if (urls.isEmpty()) {
            return;
        }
        // Every job shows its own errors (a file gone, no permission, no
        // room), as in Dolphin; before, a failed action said nothing (audit F-11).
        const auto shown = [](KJob *job) {
            job->setUiDelegate(KIO::createDefaultJobUiDelegate(KJobUiDelegate::AutoHandlingEnabled, nullptr));
            return job;
        };
        if (type == QLatin1String(fileactions::Open)) {
            for (const QUrl &u : std::as_const(urls)) {
                shown(new KIO::OpenUrlJob(u))->start();
            }
        } else if (type == QLatin1String(fileactions::Copy) || type == QLatin1String(fileactions::Cut)) {
            auto *data = new QMimeData;
            data->setUrls(urls);
            KIO::setClipboardDataCut(data, type == QLatin1String(fileactions::Cut));
            QGuiApplication::clipboard()->setMimeData(data);
        } else if (type == QLatin1String(fileactions::Trash)) {
            shown(KIO::trash(urls));
        } else if (type == QLatin1String(fileactions::Delete)) {
            shown(KIO::del(urls));
        } else if (type == QLatin1String(fileactions::Properties)) {
            KPropertiesDialog::showDialog(urls, nullptr, false);
        } else if (type == QLatin1String(fileactions::OpenInNewWindow)) {
            // The folder in the file manager (the inode/directory handler).
            shown(new KIO::OpenUrlJob(urls.first(), u"inode/directory"_s))->start();
        } else if (type == QLatin1String(fileactions::Paste)) {
            // Into the folder: what the clipboard holds, as Dolphin pastes
            // (files copied or cut, or data saved as a new file).
            shown(KIO::paste(QGuiApplication::clipboard()->mimeData(), urls.first()));
        } else if (type == QLatin1String(fileactions::Rename)) {
            KFileItemList items;
            for (const QUrl &u : std::as_const(urls)) {
                items << KFileItem(u);
            }
            auto *dialog = new KIO::RenameFileDialog(items, nullptr);
            // Not modal: a modal dialog would take the input of every pie
            // this host opens until it is closed.
            dialog->setWindowModality(Qt::NonModal);
            dialog->setAttribute(Qt::WA_DeleteOnClose);
            dialog->show();
        } else if (type == QLatin1String(fileactions::Duplicate)) {
            // Beside each one, under a free name ("note (1).txt").
            for (const QUrl &u : std::as_const(urls)) {
                const QUrl url = u.adjusted(QUrl::StripTrailingSlash);
                const QUrl dir = url.adjusted(QUrl::RemoveFilename);
                QUrl copy = dir;
                copy.setPath(dir.path() + KFileUtils::suggestName(dir, url.fileName()));
                shown(KIO::copyAs(url, copy));
            }
        } else if (type == QLatin1String(fileactions::MoveTo) || type == QLatin1String(fileactions::CopyTo)) {
            // A folder to put them in, then KIO moves or copies them there.
            // Not modal (see Rename); the host keeps answering meanwhile.
            const bool move = type == QLatin1String(fileactions::MoveTo);
            auto *dialog = new QFileDialog(nullptr, move ? u"Move to"_s : u"Copy to"_s); // PLACEHOLDER wording
            dialog->setFileMode(QFileDialog::Directory);
            dialog->setOption(QFileDialog::ShowDirsOnly);
            dialog->setDirectoryUrl(urls.first().adjusted(QUrl::StripTrailingSlash | QUrl::RemoveFilename));
            dialog->setWindowModality(Qt::NonModal);
            dialog->setAttribute(Qt::WA_DeleteOnClose);
            connect(dialog, &QFileDialog::urlSelected, this, [urls, move, shown](const QUrl &destination) {
                if (move) {
                    shown(KIO::move(urls, destination));
                } else {
                    shown(KIO::copy(urls, destination));
                }
            });
            dialog->show();
        }
    }

    /// Asks KWin where the pointer is: a KWin script reads workspace.cursorPos
    /// and calls PlaceIs() back (as tick-tock-input's first-test script
    /// passes Meta's position), with the client area's position of the
    /// window of process `pid` (the active one first) when `pid` is not 0.
    /// Without an answer in 500 ms, the middle of the screen.
    void askPointer(quint32 pid)
    {
        const QString dir = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation) + u"/tick-tock"_s;
        QDir().mkpath(dir);
        const QString script = dir + u"/context-pies-pointer.js"_s;
        QFile f(script);
        if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            f.write("var pid = " + QByteArray::number(pid) + ", wx = \"\", wy = \"\";\n"
                    "if (pid > 0) {\n"
                    "    var found = null;\n"
                    "    for (const w of workspace.windowList()) {\n"
                    "        if (w.pid === pid && !w.deleted && (!found || w.active)) { found = w; }\n"
                    "    }\n"
                    "    if (found) { wx = String(found.clientGeometry.x); wy = String(found.clientGeometry.y); }\n"
                    "}\n"
                    "callDBus(\"org.ticktock.ContextPies\", \"/ContextPies\", \"org.ticktock.ContextPies\", \"PlaceIs\",\n"
                    "         String(workspace.cursorPos.x), String(workspace.cursorPos.y), wx, wy);\n");
        }
        f.close(); // written out before KWin reads it (audit F-17)
        unloadPointerScript();
        QDBusMessage load = QDBusMessage::createMethodCall(u"org.kde.KWin"_s, u"/Scripting"_s, u"org.kde.kwin.Scripting"_s, u"loadScript"_s);
        load << script << pointerScriptName;
        const QDBusMessage reply = QDBusConnection::sessionBus().call(load, QDBus::Block, 300);
        if (reply.type() == QDBusMessage::ReplyMessage && !reply.arguments().isEmpty() && reply.arguments().first().toInt() >= 0) {
            QDBusMessage run = QDBusMessage::createMethodCall(u"org.kde.KWin"_s, u"/Scripting/Script%1"_s.arg(reply.arguments().first().toInt()),
                                                              u"org.kde.kwin.Script"_s, u"run"_s);
            QDBusConnection::sessionBus().asyncCall(run);
        }
        QTimer::singleShot(500, this, [this, serial = m_pendingSerial] {
            if (m_pending && m_pending->serial == serial) {
                openPending(QGuiApplication::primaryScreen()->geometry().center(), std::nullopt);
            }
        });
    }
    void unloadPointerScript()
    {
        QDBusMessage unload = QDBusMessage::createMethodCall(u"org.kde.KWin"_s, u"/Scripting"_s, u"org.kde.kwin.Scripting"_s, u"unloadScript"_s);
        unload << pointerScriptName;
        QDBusConnection::sessionBus().asyncCall(unload);
    }
    /// Opens the menu waiting for the pointer, and answers its ShowMenu call:
    /// at the pointer, or, opened from the keyboard, on the focused item's
    /// middle when the caller's window was found (rule 2.18).
    void openPending(QPoint at, std::optional<QPoint> window)
    {
        if (!m_pending) {
            return;
        }
        const Pending p = *m_pending;
        m_pending.reset();
        unloadPointerScript();
        // From the Context slice (ShowContextAt): at the slice's point, not
        // wherever the pointer went since (from the keyboard: the item).
        if (m_context && p.pid != 0 && p.pid == m_context->pid && m_context->input != u"keyboard"_s) {
            at = m_context->at;
        }
        if (p.anchor && window) {
            at = *window + QPoint(p.anchor->x() + p.anchor->width() / 2, p.anchor->y() + p.anchor->height() / 2);
            qInfo("tick-tock-context-pies: opened from the keyboard: at the focused item (%d, %d)", at.x(), at.y());
        }
        if (p.target && window) {
            m_content = p.target->translated(*window);
        }
        // Not without its window's place: the press then counts as let go.
        const bool stroke = m_stroke && window && m_stroke->service == p.service && m_stroke->path == p.path && !(m_stroke->released && !m_stroke->moved);
        m_summonHeld = stroke;
        if (stroke) {
            at = *window + m_stroke->press; // the stroke's directions start there, wherever the pointer is by now
        }
        m_listForm = p.list;
        m_listHeld = p.held && (stroke || !m_stroke);
        // The menu the Context slice asked for opens in the home pie's place,
        // which folded into its hub as it handed over (audit F-04).
        m_swapInNext = m_context && p.pid != 0 && p.pid == m_context->pid;
        const bool ok = openMenu(p.menu, p.options, p.service, p.path, at.x(), at.y());
        m_swapInNext = false;
        if (ok && p.anchor && m_window) {
            QMetaObject::invokeMethod(m_window->property("contextPie").value<QObject *>(), "openedByKey");
        }
        m_content.reset();
        m_listForm = false;
        m_listHeld = false;
        m_summonHeld = false;
        if (stroke && ok) {
            m_stroke->window = *window;
            m_stroke->pie = m_window;
            if (m_stroke->at) {
                passStroke(); // it went on, or was let go, while the pie opened
            }
        } else {
            m_stroke.reset();
        }
        QDBusConnection::sessionBus().send(p.call.createReply(ok));
        contextAnswered(p.pid, ok);
    }

    /// The Context slice waiting (ShowContextAt).
    struct ContextAsk {
        QDBusMessage call;
        quint64 serial = 0;
        QPoint at;
        QString input;
        quint32 pid = 0; ///< The app whose menu it waits for, once KWin said.
        QString window; ///< That window's KWin id, for the window pie ("" for none).
        QVariantMap windowState; ///< Its window pie state (src/kwinscript's).
        bool fallingBack = false; ///< The window pie is opening in its place.
    };
    std::optional<ContextAsk> m_context;
    quint64 m_contextSerial = 0;
    static constexpr int contextTimeoutMs = 1500;
    static inline const QString contextScriptName = u"ticktock-context-pies-context"_s;
    /// Answers ShowContextAt: a menu from its app (`pid`) opened (`ok`), or,
    /// with `final`, nothing will come.
    /// Nothing readable at the Context slice's point. Over a window: that
    /// window's pie, as its title bar gives it, in the home pie's place, so
    /// the slice always opens a pie (RC report, 2026-12-13). Over no window
    /// (the Table, the wallpaper): false, and the caller goes on; the Table's
    /// pie has no interface to open it from here yet.
    void contextFallback()
    {
        if (!m_context || m_context->fallingBack) {
            return;
        }
        if (m_context->window.isEmpty() || !openWindowPie) {
            contextAnswered(m_context->pid, false, true);
            return;
        }
        qInfo("tick-tock-context-pies: Context: no readable menu there: the window pie");
        m_context->fallingBack = true;
        // The window pie opens once tick-tock-windows answers (or not) whether
        // the window is grouped, at most a quarter second later.
        m_swapInNext = true;
        openWindowPie(m_context->window, m_context->windowState, m_context->at, [this, serial = m_context->serial](bool ok) {
            m_swapInNext = false;
            if (m_context && m_context->serial == serial) {
                QDBusConnection::sessionBus().send(m_context->call.createReply(ok));
                m_context.reset();
            }
        });
    }
    void contextAnswered(quint32 pid, bool ok, bool final = false)
    {
        if (!m_context || (!final && (pid == 0 || pid != m_context->pid))) {
            return;
        }
        QDBusConnection::sessionBus().send(m_context->call.createReply(ok));
        m_context.reset();
    }
    /// Loads and runs a short KWin script, replacing one of the same name.
    void runKWinScript(const QString &name, const QByteArray &code)
    {
        const QString dir = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation) + u"/tick-tock"_s;
        QDir().mkpath(dir);
        const QString script = dir + u"/"_s + name + u".js"_s;
        QFile f(script);
        if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            f.write(code);
        }
        f.close();
        unloadKWinScript(name);
        QDBusMessage load = QDBusMessage::createMethodCall(u"org.kde.KWin"_s, u"/Scripting"_s, u"org.kde.kwin.Scripting"_s, u"loadScript"_s);
        load << script << name;
        const QDBusMessage reply = QDBusConnection::sessionBus().call(load, QDBus::Block, 300);
        if (reply.type() == QDBusMessage::ReplyMessage && !reply.arguments().isEmpty() && reply.arguments().first().toInt() >= 0) {
            QDBusMessage run = QDBusMessage::createMethodCall(u"org.kde.KWin"_s, u"/Scripting/Script%1"_s.arg(reply.arguments().first().toInt()),
                                                              u"org.kde.kwin.Script"_s, u"run"_s);
            QDBusConnection::sessionBus().asyncCall(run);
        }
    }
    void unloadKWinScript(const QString &name)
    {
        QDBusMessage unload = QDBusMessage::createMethodCall(u"org.kde.KWin"_s, u"/Scripting"_s, u"org.kde.kwin.Scripting"_s, u"unloadScript"_s);
        unload << name;
        QDBusConnection::sessionBus().asyncCall(unload);
    }

    bool m_folding = false; ///< The pie has closed; its close motion is playing.
    bool m_appPie = false; ///< The open pie is an app-icon pie (ShowAppActions).
    QPointer<QQuickWindow> m_awaitsHome; ///< The one of them whose place the home pie takes.
    QList<QObject *> m_leaving; ///< Surfaces of pies that gave way to another, folding (swapOut).
    bool m_swapInNext = false; ///< The pie about to open takes the home pie's place (the Context slice).

public:
    /// Opens the window pie for a KWin window id and state at a point, then
    /// says whether it opened (set in main(): the WindowPieService's).
    std::function<void(const QString &window, const QVariantMap &state, QPoint at, std::function<void(bool)> done)> openWindowPie;

private:
    std::optional<Last> m_last;
    std::optional<std::pair<QString, QString>> m_held; ///< An app menu not yet told "closed".
    bool m_goingHome = false;
    QString m_zoomKey;
    bool m_list = false;
    QStringList m_targetUrls; ///< The open pie's files (ShowFileActions), for the search.
    QStringList m_nextTargetUrls; ///< ... for the pie about to open.
    /// The right-press that opened the menu and may go on as a stroke, or the
    /// finger that held a title bar (no service; its points are the desktop's).
    struct HeldStroke {
        QString service, path; ///< The menu it opened.
        QPoint press; ///< Where it was made, in its window.
        std::optional<QPoint> window; ///< Its window's place, once the pie is open.
        QPointer<QQuickWindow> pie; ///< The pie it opened: no other one gets it.
        std::optional<QPoint> at; ///< Where it is now, in that window.
        bool moved = false, released = false;
        bool passed = false; ///< The pie has had a move of it.
        bool undone = false; ///< It was no hold: no pie (cancelStroke).
    };
    std::optional<HeldStroke> m_stroke;
    QString m_summonInput; ///< For the next openDocument(): the input that asked for it, where known.
    /// ExpectStroke()'s, until its pie is open: apart from m_stroke, so that
    /// it takes nothing from a stroke that is going on.
    std::optional<HeldStroke> m_expected;
    bool m_expectedOpens = false; ///< Its pie is opening (openExpected).
    QTimer m_expectedLimit;
    QDBusServiceWatcher *m_strokeCaller = nullptr;
    /// Its caller asks for the pie right after: longer only on a busy computer.
    static constexpr int expectedStrokeMs = 2000;
    bool m_summonHeld = false; ///< For openDocument(): the pie is summoned by a press still down.
    QObject *contextPie() const
    {
        return m_window ? m_window->property("contextPie").value<QObject *>() : nullptr;
    }
    /// Gives the pie what the held press did since the last time.
    void passStroke()
    {
        QObject *pie = m_stroke->pie == m_window ? contextPie() : nullptr;
        if (pie && m_stroke->moved) {
            const QPointF p = *m_stroke->window + *m_stroke->at - m_origin;
            // Let go at once: the pie first learns where, as from any pointer.
            if (m_stroke->released && !m_stroke->passed) {
                QMetaObject::invokeMethod(pie, "stroke", Q_ARG(qreal, p.x()), Q_ARG(qreal, p.y()), Q_ARG(bool, false));
            }
            m_stroke->passed = true;
            QMetaObject::invokeMethod(pie, "stroke", Q_ARG(qreal, p.x()), Q_ARG(qreal, p.y()), Q_ARG(bool, m_stroke->released));
        } else if (pie && m_stroke->released) {
            QMetaObject::invokeMethod(pie, "strokeEnds");
        }
        if (m_stroke && (m_stroke->released || !pie)) {
            m_stroke.reset();
        }
    }
    struct Pending {
        SourceMenu menu;
        TranslateOptions options;
        QString service, path;
        QDBusMessage call;
        quint64 serial = 0;
        std::optional<QRect> anchor; ///< Opened from the keyboard: the focused item, in the caller's window.
        std::optional<QRect> target; ///< The selected item the menu is for, in the caller's window.
        quint32 pid = 0; ///< The caller's process, to find its window.
        bool list = false; ///< Opens as the themed classic list (asked for, or the settings).
        bool held = false; ///< Asked for by a right-press still held (x-ticktock-form).
    };
    /// While a menu opens: it opens as the themed classic list (rule 2.41).
    bool m_listForm = false;

    /// A window's menu bar, exported over the appmenu protocol.
    struct AppMenu {
        QString service, path; ///< Its DBusMenu.
        QString app; ///< The app's desktop file id.
        QString title; ///< The app's name, for the hub.
    };
#if TICKTOCK_HAVE_TASKMANAGER
    /// The task row of `window` (KWin's internalId, braces optional), or -1;
    /// `active` gets the active window's row.
    int taskRowOf(const QString &window, int *active = nullptr) const
    {
        using TaskManager::AbstractTasksModel;
        const auto bare = [](QString id) {
            return id.remove(u'{').remove(u'}').trimmed().toLower();
        };
        const QString wanted = bare(window);
        int match = -1;
        for (int r = 0; m_tasks && r < m_tasks->rowCount(); ++r) {
            const QModelIndex i = m_tasks->index(r, 0);
            const QVariantList ids = i.data(AbstractTasksModel::WinIdList).toList();
            if (!wanted.isEmpty() && std::any_of(ids.begin(), ids.end(), [&](const QVariant &id) {
                    return bare(id.toString()) == wanted;
                })) {
                match = r;
            }
            if (active && i.data(AbstractTasksModel::IsActive).toBool()) {
                *active = r;
            }
        }
        return match;
    }
#endif

public:
    /// The Qt bridge (`org.ticktock.QtBridge.pid<pid>`) of the app that owns
    /// `window` (KWin's internalId) and that window's title, for the window
    /// pie's Menu bar item; empty when the app has no bridge (not a Qt app,
    /// or the ticktock theme is off in it) or the host has no LibTaskManager.
    std::pair<QString, QString> bridgeOfWindow(const QString &window) const
    {
#if TICKTOCK_HAVE_TASKMANAGER
        using TaskManager::AbstractTasksModel;
        const int row = taskRowOf(window);
        if (row < 0) {
            return {};
        }
        const QModelIndex i = m_tasks->index(row, 0);
        const QString bridge = u"org.ticktock.QtBridge.pid%1"_s.arg(i.data(AbstractTasksModel::AppPid).toUInt());
        QDBusConnectionInterface *bus = QDBusConnection::sessionBus().interface();
        if (!bus || !bus->isServiceRegistered(bridge)) {
            return {};
        }
        return {bridge, i.data(Qt::DisplayRole).toString()};
#else
        Q_UNUSED(window)
        return {};
#endif
    }
    /// The window pie offered the Menu bar item for `window`: whom to ask.
    void offerMenuBar(const QString &window, const QString &bridge, const QString &caption, bool shown)
    {
        m_menuBarWindows.insert(window, {bridge, caption, shown});
    }

private:
    /// Windows the window pie offered the Menu bar item for.
    struct MenuBarWindow {
        QString bridge, caption;
        bool shown = true;
    };
    QHash<QString, MenuBarWindow> m_menuBarWindows;
    /// The window pie's Menu bar item: the app shows or hides the bar
    /// itself, through its Qt bridge (SetMenuBarShown), with its own "Show
    /// Menubar" action where it has one. A flip gives the new state; run any
    /// other way (a search result), it turns the bar the other way. One way.
    void setMenuBarShown(const QString &window, bool flip, bool checked)
    {
        const auto it = m_menuBarWindows.find(window);
        if (it == m_menuBarWindows.end()) {
            qWarning().noquote() << "window pie: no menu bar known for" << window;
            return;
        }
        const bool shown = flip ? checked : !it->shown;
        it->shown = shown;
        QDBusMessage m = QDBusMessage::createMethodCall(it->bridge, u"/QtBridge"_s, u"org.ticktock.QtBridge"_s, u"SetMenuBarShown"_s);
        m << it->caption << shown;
        QDBusConnection::sessionBus().asyncCall(m);
        qInfo("tick-tock-context-pies: menu bar %s", shown ? "shown" : "hidden");
    }

    /// The menu bar of `window` (KWin's internalId), or of the active window
    /// when no window has that id.
    std::optional<AppMenu> appMenuOf(const QString &window) const
    {
#if TICKTOCK_HAVE_TASKMANAGER
        if (!m_tasks) {
            return std::nullopt;
        }
        using TaskManager::AbstractTasksModel;
        int active = -1;
        const int match = taskRowOf(window, &active);
        const int row = match >= 0 ? match : active;
        if (row < 0) {
            return std::nullopt;
        }
        qInfo("tick-tock-context-pies: the menu bar of %s", match >= 0 ? "the window with that id" : "the active window");
        const QModelIndex i = m_tasks->index(row, 0);
        AppMenu bar;
        bar.service = i.data(AbstractTasksModel::ApplicationMenuServiceName).toString();
        bar.path = i.data(AbstractTasksModel::ApplicationMenuObjectPath).toString();
        bar.app = i.data(AbstractTasksModel::AppId).toString();
        bar.title = i.data(Qt::DisplayRole).toString();
        if (bar.service.isEmpty() || bar.path.isEmpty()) {
            // Qt apps keep their menu bar in the window (the ticktock theme
            // exports none; maintainer decision on live walk LW-72): the
            // app's own Qt bridge exports it on request.
            const QString bridge = u"org.ticktock.QtBridge.pid%1"_s.arg(i.data(AbstractTasksModel::AppPid).toUInt());
            QDBusConnectionInterface *bus = QDBusConnection::sessionBus().interface();
            if (!bus || !bus->isServiceRegistered(bridge)) {
                return std::nullopt;
            }
            QDBusMessage m = QDBusMessage::createMethodCall(bridge, u"/QtBridge"_s, u"org.ticktock.QtBridge"_s, u"ExportMenuBar"_s);
            m << bar.title;
            const QDBusMessage reply = QDBusConnection::sessionBus().call(m, QDBus::Block, 1000);
            const QString path = reply.type() == QDBusMessage::ReplyMessage && !reply.arguments().isEmpty() ? reply.arguments().first().toString() : QString();
            if (path.isEmpty()) {
                return std::nullopt;
            }
            qInfo("tick-tock-context-pies: the menu bar from the app's Qt bridge");
            bar.service = bridge;
            bar.path = path;
        }
        return bar;
#else
        Q_UNUSED(window)
        return std::nullopt;
#endif
    }
#if TICKTOCK_HAVE_TASKMANAGER
    std::unique_ptr<TaskManager::WaylandTasksModel> m_tasks;
#endif
    OnScreenKeyboard *m_keyboard = nullptr;
    KeyboardHandover *m_handover = nullptr; ///< What waits until the closing pie has given the keyboard back.
    /// ... asked for by a right-press with Shift held, whose release is still to come.
    bool m_listHeld = false;

    /// The classic-list settings, read again for every menu: the shell's
    /// settings page writes them while this host runs.
    static ClassicListSettings classicListSettings()
    {
        ContextMenuSettings *settings = ContextMenuSettings::self();
        settings->load();
        ClassicListSettings out;
        out.systemWide = settings->style() == ContextMenuSettings::EnumStyle::list;
        for (const QString &app : settings->listApps()) {
            out.apps.push_back(app.trimmed().toStdString());
        }
        return out;
    }
    /// While a pending menu opens: its target item on screen.
    std::optional<QRect> m_content;
    /// Largest content a hollow ring goes around, as the Table's widget
    /// rings (rule 2.39). PLACEHOLDER: the documents set no limit for icons
    /// (docs/status.md, "The file pie as a hollow ring").
    static constexpr int maxRingContent = 200;

    static std::optional<QRect> rectProperty(const QVariantMap &properties, const QString &name)
    {
        const QStringList parts = properties.value(name).toString().split(u',');
        if (parts.size() != 4) {
            return std::nullopt;
        }
        const QRect r(parts.at(0).toInt(), parts.at(1).toInt(), parts.at(2).toInt(), parts.at(3).toInt());
        return r.isValid() ? std::optional<QRect>(r) : std::nullopt;
    }
    std::optional<Pending> m_pending;
    quint64 m_pendingSerial = 0;
    static inline const QString pointerScriptName = u"ticktock-context-pies-pointer"_s;

    static QString memoryPath()
    {
        return QStandardPaths::writableLocation(QStandardPaths::GenericStateLocation) + u"/tick-tock/context-pie-slots"_s;
    }


    /// What a menu opens as.
    struct Opening {
        QString document;
        QString zoomKey;
        std::optional<QRect> ring;
        bool list = false;
        std::string what; ///< For the log: which pie, when not the dynamic one.
    };
    bool open(const SourceMenu &menu, const TranslateOptions &options, int x, int y)
    {
        if (menu.items.empty()) {
            return false;
        }
        const Opening o = openingFor(menu, options, m_listForm, true);
        if (!o.what.empty()) {
            qInfo("tick-tock-context-pies: %s", o.what.c_str());
        }
        return openDocument(o.document, x, y, o.zoomKey, o.ring, o.list, o.list && m_listHeld);
    }

    /// The pie for a menu. `remember`: its places go into the slot memory
    /// (rule 2.30), once for each opening.
    Opening openingFor(const SourceMenu &menu, TranslateOptions options, bool list, bool remember)
    {
        std::optional<QRect> ring;
        if (m_content && m_content->width() <= maxRingContent && m_content->height() <= maxRingContent) {
            ring = m_content;
        }
        // The themed classic list (rule 2.41): the app's own menu, its items
        // in its own order, never the file pie's categories (maintainer
        // decision 2026-12-01, docs/decisions.md 16); nothing anchored or
        // remembered, so the slot memory is not touched.
        if (list || classicListSettings().systemWide) {
            options.appOrder = true;
            return {QString::fromStdString(toMenuDocument(translate(menu, options))), QLatin1String(zoomkeys::Context), std::nullopt, true, {}};
        }
        // A file manager's item menu (Dolphin's, over the Qt bridge) opens as
        // the file pie, filled with the app's own actions (maintainer
        // decision 2026-11-30); everything else as the dynamic pie.
        if (auto files = fileItemMenu(menu)) {
            // An image viewer's file menu (Gwenview's image view) is about an
            // image even with no Set as Wallpaper in it (live walk LW-65).
            if (!files->image && !files->folder) {
                const KService::Ptr service = KService::serviceByDesktopName(QString::fromStdString(std::string(desktopIdStem(options.app))));
                if (service) {
                    std::vector<std::string> types;
                    for (const QString &m : service->mimeTypes()) {
                        types.push_back(m.toStdString());
                    }
                    files->image = imageViewerApp(types);
                }
            }
            // Over the file's icon, a hollow ring around it (rule 2.32) when
            // it is small enough; else the full pie.
            return {arrangedDocument(filePie(*files), zoomKeyFor(*files)), QLatin1String(zoomKeyFor(*files)), ring, false,
                    files->folder ? "a file menu: the folder pie" : "a file menu: the file pie"};
        }
        // Dolphin's menu on empty space: eight fixed places (the maintainer,
        // 2026-12-18). The size is the folder pie's: it is about a folder.
        if (isFolderViewMenu(menu)) {
            return {arrangedDocument(folderViewPie(menu), "folder-view"), QLatin1String(zoomkeys::Folder), std::nullopt, false,
                    "a folder's empty space: the folder view pie"};
        }
        // A game library's tile menu (ShowMenu's target kind "game") opens as
        // the game-tile pie (atlas p. 71, approved 2026-12-02), a hollow ring
        // around the tile when the library says where it is (rule 2.32).
        if (options.targetKind == "game") {
            return {arrangedDocument(gamePie(gameTarget(menu)), zoomkeys::Game), QLatin1String(zoomkeys::Game), ring, false, "a game tile: the game-tile pie"};
        }
        // A menu for a link opens as the link pie (atlas p. 68, approved
        // 2026-12-01): its own kind of target, five categories. It comes
        // before the text pie, since a text view's menu on a link has the
        // text actions too.
        if (const auto link = linkItemMenu(menu)) {
            return {arrangedDocument(linkPie(*link), zoomkeys::Link), QLatin1String(zoomkeys::Link), std::nullopt, false, "a link menu: the link pie"};
        }
        // An app's menu for an image it shows (a gallery, a chat, a web page)
        // opens as the image pie (atlas p. 69, approved 2026-12-02): the file
        // pie's eight categories. After the link pie: an image that is a link
        // opens as the link pie.
        if (const auto image = imageItemMenu(menu)) {
            return {arrangedDocument(imagePie(*image), zoomkeys::Image), QLatin1String(zoomkeys::Image), ring, false, "an image menu: the image pie"};
        }
        // A text widget's menu opens as the text-selection pie (atlas p. 67,
        // approved 2026-12-01), filled with the app's own actions; around
        // the selection as a hollow ring when there is one (rule 2.32).
        if (auto text = textItemMenu(menu)) {
            text->keyboard = textKeyboardFor(m_keyboard->available(), m_keyboard->visible());
            return {arrangedDocument(textPie(*text), zoomkeys::Text), QLatin1String(zoomkeys::Text), ring, false, "a text menu: the text-selection pie"};
        }
        // Forgetting slices gone for long, only when the settings ask (audit F-09).
        {
            ContextMenuSettings *settings = ContextMenuSettings::self();
            settings->load();
            using F = TranslateOptions::Forgetting;
            options.forgetting.mode = settings->forgetSlices() == ContextMenuSettings::EnumForgetSlices::afterOpenings ? F::AfterOpenings
                : settings->forgetSlices() == ContextMenuSettings::EnumForgetSlices::afterDays                       ? F::AfterDays
                                                                                                                     : F::Never;
            options.forgetting.openings = settings->forgetAfterOpenings();
            options.forgetting.days = settings->forgetAfterDays();
            options.forgetting.today = QDateTime::currentSecsSinceEpoch() / 86400;
        }
        // Slot memory (rule 2.30), shared with other processes under a lock.
        QString document;
        SlotMemory read;
        if (!remember) {
            // The same places again, and nothing written.
            if (QFile in(memoryPath()); in.open(QIODevice::ReadOnly)) {
                read.load(in.readAll().toStdString());
            }
            options.memory = &read;
            options.forgetting = {};
            document = QString::fromStdString(toMenuDocument(translate(menu, options)));
        } else if (!updateSlotMemory(memoryPath(), [&](SlotMemory &memory) {
                       options.memory = &memory;
                       document = QString::fromStdString(toMenuDocument(translate(menu, options)));
                   })) {
            qWarning("tick-tock-context-pies: the slot memory is locked; this pie is laid out without it");
            options.memory = nullptr;
            document = QString::fromStdString(toMenuDocument(translate(menu, options)));
        }
        // Over a selection the menu is for (a text selection, a selected
        // item), a hollow ring around it when it is small enough (rule 2.32;
        // decision 35's 200 px); else the full pie.
        return {document, QLatin1String(zoomkeys::Context), ring, false, {}};
    }

public:
    /// Opens a finished menu document at (x, y): the window pie and other
    /// case-specific pies that need no translation. `zoomKey`: the pie whose
    /// remembered zoom it opens at (zoomkeys in filepie.h). `list`: as the
    /// themed classic list beside (x, y) (rule 2.41); `ring` does not apply
    /// then. `held`: the list was summoned by a right-press still held (Shift
    /// held on it), so releasing in place chooses nothing. With Style=list in
    /// ticktockrc every menu opens as the list, the window pie, tray menus and
    /// file pies included.
    bool openDocument(const QString &document, int x, int y, const QString &zoomKey, std::optional<QRect> ring = std::nullopt, bool list = false,
                      bool held = false)
    {
        if (!list && classicListSettings().systemWide) {
            list = true;
        }
        if (m_expected && !m_expectedOpens) {
            m_expected.reset(); // another pie came first: the stroke is not for a later one
        }
        // A pie still open gives way to this one: its app hears "closed" as
        // for any dismissal, so a QMenu::exec() waiting on it returns. It
        // folds into its hub while this one opens in its place (audit F-04).
        const bool swapped = !list && swapOutSurface();
        if (!swapped) {
            closeSurface();
        }
        releaseHeld(); // a new pie: no way back to the one before
        // The Context slice says which input chose it (ShowContextAt).
        const QString summonInput = m_swapInNext && m_context ? m_context->input : std::exchange(m_summonInput, QString());
        m_last.reset();
        m_document = document;
        m_zoomKey = zoomKey;
        m_appPie = false; // openAppActions sets it once its pie is open
        m_list = list;
        m_targetUrls = std::exchange(m_nextTargetUrls, {});
        m_chose = false;
        m_menuService.clear(); // ShowMenu and ShowTrayMenu set it again once open
        m_menuPath.clear();
        QObject *obj = m_component.createWithInitialProperties({{u"host"_s, QVariant::fromValue<QObject *>(this)}});
        m_window = qobject_cast<QQuickWindow *>(obj);
        if (!m_window) {
            delete obj;
            qWarning().noquote() << m_component.errorString();
            return false;
        }
        // A modal window of this host (KIO's "Choose Application", which
        // "Open With…" shows) blocks Qt's input to every other window of the
        // host: a pie opened while one was up took no key and no click, yet
        // it covered the screen and held the keyboard. Qt never blocks a
        // modal window's transient child: the pie becomes one.
        if (QWindow *modal = QGuiApplication::modalWindow()) {
            m_window->setTransientParent(modal);
        }
        // An open pie keeps the keyboard (rule 1.11). Its surface is a
        // "utility" window (the scope below), which KWin leaves out of its
        // focus chain: when KWin picks a window to focus anew (the activity
        // or the virtual desktop changed under the open pie), it leaves none
        // focused, and keys would reach nothing. A window that opens while
        // the pie is up is activated by KWin, keyboard and all. The pie asks
        // for the focus back, unless a newer pie took over; once it closes,
        // KWin activates that window again.
        connect(m_window, &QWindow::activeChanged, this, [this, w = QPointer<QQuickWindow>(m_window)] {
            if (w && w == m_window && !w->isActive() && w->isVisible() && !m_folding && pieOpen() && ownsActivePie()) {
                qInfo("tick-tock-context-pies: the open pie lost the keyboard; asking for it back");
                takeKeyboardBack(w);
            }
        });
        // On the screen the point is on (the primary one for a point on
        // none), with the point and the ring in that screen's coordinates:
        // callers give points on the whole desktop (audit F-06).
        QScreen *screen = QGuiApplication::screenAt(QPoint(x, y));
        if (!screen) {
            screen = QGuiApplication::primaryScreen();
        }
        m_origin = screen->geometry().topLeft();
        x -= m_origin.x();
        y -= m_origin.y();
        if (ring) {
            ring->translate(-m_origin);
        }
        m_window->setScreen(screen);
        m_window->setGeometry(screen->geometry());
        // What a screen reader names the overlay on focus: the target and
        // what this is, a pie or the classic list (PLACEHOLDER wording;
        // audit F-19, phase 7.1).
        const QString target = targetLabel();
        const QString kind = m_list ? u"context menu"_s : u"context pie"_s;
        m_window->setTitle(target.isEmpty() ? (m_list ? u"Context menu"_s : u"Context pie"_s) : target + u" – "_s + kind);
        auto *layer = LayerShellQt::Window::get(m_window);
        layer->setLayer(LayerShellQt::Window::LayerOverlay);
        layer->setAnchors(LayerShellQt::Window::Anchors(LayerShellQt::Window::AnchorTop | LayerShellQt::Window::AnchorBottom | LayerShellQt::Window::AnchorLeft
                                                        | LayerShellQt::Window::AnchorRight));
        layer->setExclusiveZone(-1);
        layer->setKeyboardInteractivity(LayerShellQt::Window::KeyboardInteractivityExclusive);
        // The scope is the kind of window KWin takes the surface for. One it
        // does not know makes an ordinary window, which KWin's "Scale" effect
        // (on by default) grows from 80 % about its middle as it opens: on a
        // surface the size of the screen, a pie near an edge or a corner slid
        // in from the middle of the screen, and in another pie's place it grew
        // over the disc that is there. "utility" is a kind that no opening
        // effect of KWin's animates: the pie opens with only its theme's own
        // motion (maintainer decision, 2026-12-17). Other windows keep it.
        layer->setScope(u"utility"_s);
        m_window->show();
        // Which output the surface is on and at what scale, once it draws: on
        // a fractional output (1.25) Qt takes wp_fractional_scale_v1 with a
        // viewport and draws at that ratio, not at KWin's whole-number
        // buffer scale of 2, downscaled (RC audit, 2026-12-13).
        connect(
            m_window, &QQuickWindow::frameSwapped, this,
            [w = QPointer<QQuickWindow>(m_window)] {
                if (w && w->screen()) {
                    qInfo().noquote() << "tick-tock-context-pies: the pie is on" << w->screen()->name() << "at devicePixelRatio" << w->devicePixelRatio();
                }
            },
            Qt::SingleShotConnection);

        QObject *pie = m_window->property("contextPie").value<QObject *>();
        // In another pie's place (one this host swapped out, or the home pie
        // that handed over to the Context slice): no bloom, the slices unfold
        // from the hub (pie engine's swapIn, for this one summon).
        if (QObject *controller = pieController(); controller && (swapped || m_swapInNext)) {
            controller->setProperty("swapIn", true);
        }
        pie->setProperty("summonHeld", m_summonHeld);
        pie->setProperty("summonInput", summonInput);
        const ticktock::contextpies::PieOpenResult opened = list ? ticktock::contextpies::openContextList(pie, m_document, x, y, zoomKey, held)
                                                                 : ticktock::contextpies::openContextPie(pie, m_document, x, y, zoomKey, ring);
        bool ok = opened.opened;
        if (list) {
            qInfo("tick-tock-context-pies: as the classic list at (%d, %d)", x, y);
        } else if (ring) {
            qInfo("tick-tock-context-pies: a hollow ring around (%d, %d, %d x %d)", ring->x(), ring->y(), ring->width(), ring->height());
        }
        if (!opened.called) {
            qWarning("tick-tock-context-pies: ContextPie.%s could not be called", list ? "openList" : ring ? "openRing" : "openMenu");
        }
        // Test only (e2e qtbridge): refuse every pie, as the engine refuses a
        // menu it cannot read, so the callers' fallbacks can be checked.
        if (ok && qEnvironmentVariableIntValue("TICKTOCK_CONTEXTPIES_TEST_REFUSE") == 1) {
            pie->setProperty("visible", false);
            QMetaObject::invokeMethod(pie, "dismiss");
            ok = false;
        }
        if (!ok) {
            // Keep what was refused, for the report.
            const QString dir = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation) + u"/tick-tock"_s;
            QDir().mkpath(dir);
            QFile f(dir + u"/refused-menu.json"_s);
            if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
                f.write(m_document.toUtf8());
            }
            qWarning().noquote() << "the engine refused the menu:" << pieController()->property("lastError").toString() << "(saved in" << f.fileName() + u")"_s;
            closeSurface();
        }
        return ok;
    }

private:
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
            if (!v.toMap().value(u"back"_s).toBool()) {
                out << v.toMap().value(key).toString();
            }
        }
        return out.join(u'|');
    }
    /// The newest level's Back slice (the pie engine adds one to every child
    /// pie in a node chain, decision 32): "<label>@<degrees>", or "".
    QString backSlice() const
    {
        for (const QVariant &v : newestLevel().value(u"slices"_s).toList()) {
            const QVariantMap m = v.toMap();
            if (m.value(u"back"_s).toBool()) {
                return u"%1@%2"_s.arg(m.value(u"label"_s).toString()).arg(qRound(m.value(u"center"_s).toDouble()));
            }
        }
        return {};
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
            if (m.value(u"back"_s).toBool()) {
                continue; // BackSlice
            }
            out << u"%1@%2%3"_s.arg(m.value(u"id"_s).toString())
                       .arg(qRound(m.value(u"center"_s).toDouble()))
                       .arg(m.value(u"enabled"_s).toBool() ? QString() : u" dim"_s);
        }
        return out.join(u'|');
    }
    QString checkedIds() const
    {
        QStringList out;
        for (const QVariant &v : newestLevel().value(u"slices"_s).toList()) {
            if (v.toMap().value(u"checked"_s).toBool()) {
                out << v.toMap().value(u"id"_s).toString();
            }
        }
        return out.join(u'|');
    }
    QObject *openReel() const
    {
        QObject *pie = m_window ? m_window->property("contextPie").value<QObject *>() : nullptr;
        QObject *controls = pie ? pie->property("controls").value<QObject *>() : nullptr;
        return controls ? controls->property("reel").value<QObject *>() : nullptr;
    }
    QString reelNames() const
    {
        const QObject *reel = openReel();
        return reel ? reel->property("sortedLabels").toStringList().join(u'|') : QString();
    }
    QString reelMarker() const
    {
        const QObject *reel = openReel();
        return reel ? reel->property("markerLabel").toString() : QString();
    }
    int levelForm() const
    {
        return newestLevel().value(u"form"_s, -1).toInt();
    }
    bool pieHollow() const
    {
        QObject *pie = pieController();
        const QVariantList levels = pie ? pie->property("levels").toList() : QVariantList();
        return !levels.isEmpty() && levels.first().toMap().value(u"hollow"_s).toBool();
    }
    double motionScale() const
    {
        QObject *pie = m_window ? m_window->property("contextPie").value<QObject *>() : nullptr;
        return pie ? pie->property("motionScale").toDouble() : 0.0;
    }
    bool keyboardReady() const
    {
        if (!m_window || !m_window->isActive() || !pieOpen()) {
            return false;
        }
        // A modal window of this host that the pie is not a transient child
        // of takes the keys first: Qt drops them for the pie.
        const QWindow *modal = QGuiApplication::modalWindow();
        if (modal && modal != m_window && modal->modality() == Qt::ApplicationModal && !modal->isAncestorOf(m_window, QWindow::IncludeTransients)) {
            return false;
        }
        auto *input = m_window->findChild<QQuickItem *>(u"pieInput"_s);
        return input && input->hasActiveFocus();
    }
    bool listForm() const
    {
        QObject *pie = pieController();
        return pie && pie->property("listForm").toBool();
    }
    QString zoomKey() const
    {
        QObject *pie = pieController();
        return pie ? pie->property("activeZoomKey").toString() : QString();
    }
    QString pieCenter() const
    {
        QObject *pie = pieController();
        const QVariantList levels = pie ? pie->property("levels").toList() : QVariantList();
        if (levels.isEmpty()) {
            return {};
        }
        const QVariantMap l = levels.first().toMap();
        return u"%1,%2"_s.arg(qRound(l.value(u"x"_s).toDouble()) + m_origin.x()).arg(qRound(l.value(u"y"_s).toDouble()) + m_origin.y());
    }
    QString lastAction() const
    {
        return m_lastAction;
    }
    bool surfaceClosing() const
    {
        return m_folding;
    }
    int swappingOut() const
    {
        return int(m_leaving.size());
    }
    bool swappedIn() const
    {
        QObject *pie = pieController();
        return pie && pie->property("swappedIn").toBool();
    }
    bool searchActive() const
    {
        return m_window && m_window->property("searchActive").toBool();
    }
    QString searchChip() const
    {
        return m_window ? m_window->property("searchChip").toString() : QString();
    }
    QString surfaceScreen() const
    {
        return m_window && m_window->screen() ? m_window->screen()->name() : QString();
    }
    double surfaceScale() const
    {
        return m_window ? m_window->devicePixelRatio() : 0.0;
    }
    QString surfaceTitle() const
    {
        return m_window ? m_window->title() : QString();
    }
    QString menuDocument() const
    {
        return m_document;
    }

    QQmlEngine *m_engine;
    QQmlComponent m_component;
    QQuickWindow *m_window = nullptr;
    QPoint m_origin; ///< The open pie's screen's top left on the whole desktop.
    std::unique_ptr<FileActions> m_files;
    QString m_document;
    QString m_lastAction;
    bool m_chose = false;
    QString m_menuService, m_menuPath; ///< The DBusMenu the open pie came from.
    /// The app's menu whose changes the open pie follows.
    struct Watched {
        QString service, path;
        TranslateOptions options;
        SourceMenu opened; ///< The menu as the pie opened with it.
        bool open = false; ///< Its pie is open; before, changes wait.
        std::unique_ptr<MenuWatch> watch;
    };
    std::optional<Watched> m_watched;
};

/// org.ticktock.WindowPie at /WindowPie: what the KWin plugin ticktock-titlebar
/// (src/kwinplugin) reports when the title bar's context trigger fires (rules 2.17,
/// 2.40; maintainer decision of 2026-11-30). Opens the window pie
/// (windowpie.h) at the given point. PLACEHOLDER host: the pie's window
/// actions are tick-tock-windows' to run; here they are only recorded
/// (LastAction). tick-tock-windows can take this name over.
class WindowPieService : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.ticktock.WindowPie")

public:
    WindowPieService(ContextPieHost *host, QObject *parent = nullptr)
        : QObject(parent)
        , m_host(host)
    {
        loadMatrix();
    }

public Q_SLOTS:
    /// KWin's window menu was asked for (a right-click on a title bar, the
    /// barrel button, the window operations shortcut, a client-side title bar).
    Q_SCRIPTABLE void ContextTrigger(const QString &window, const QString &input, double x, double y, const QVariantMap &state)
    {
        // The matrix decides (rule 2.18): an input whose row has no context
        // trigger does not open the pie. KWin's own menu stays closed anyway.
        if (!rowSummonsContext(input)) {
            return;
        }
        open(window, state, x, y, {}, {}, input);
    }

    /// The same from a KWin script (src/kwinscript): callDBus sends whole
    /// numbers as integers.
    Q_SCRIPTABLE void ContextTrigger(const QString &window, const QString &input, int x, int y, const QVariantMap &state)
    {
        ContextTrigger(window, input, double(x), double(y), state);
    }

    /// A touch pressed on a title bar: how long a press and hold is there, in
    /// ms, and how far it may move meanwhile (`tolerance`, px), where the
    /// input's matrix row says so (rule 2.18); -1 where it has no hold.
    Q_SCRIPTABLE int TitleBarPress(const QString &window, const QString &input, double x, double y, uint id, const QVariantMap &state, double &tolerance)
    {
        Q_UNUSED(window)
        Q_UNUSED(x)
        Q_UNUSED(y)
        Q_UNUSED(id)
        Q_UNUSED(state)
        const Hold hold = holdTiming(input);
        tolerance = hold.tolerance;
        return rowHolds(input) ? hold.ms : -1;
    }
    /// It was held that long (the KWin plugin judges it, by the events' own
    /// times): the pie opens where it was pressed. The finger is still down,
    /// and what it does comes with the calls below: hold, slide and lift
    /// choose in one stroke (rule 2.17).
    Q_SCRIPTABLE void TitleBarHold(const QString &window, const QString &input, double x, double y, uint id, const QVariantMap &state)
    {
        if (!rowHolds(input)) {
            return;
        }
        m_held = Held{id, QPointF(x, y), holdTiming(input).tolerance, u"titlebar/%1"_s.arg(++m_holds)};
        m_host->expectStroke(m_held->stroke, QPoint(qRound(x), qRound(y)));
        open(window, state, x, y, {}, m_held->stroke);
    }
    Q_SCRIPTABLE void TitleBarMove(uint id, double x, double y)
    {
        stroke(id, x, y, false);
    }
    /// Let go at (x, y): over a slice that chooses it; where it was pressed,
    /// the pie stays open for taps.
    Q_SCRIPTABLE void TitleBarRelease(uint id, double x, double y)
    {
        stroke(id, x, y, true);
    }
    /// A second finger, or a lost touch: nothing is chosen and the pie stays
    /// open. `undo`: it was no hold after all, so the pie goes.
    Q_SCRIPTABLE void TitleBarCancel(uint id, bool undo)
    {
        if (m_held && m_held->id == id) {
            m_host->cancelStroke(m_held->stroke, undo);
            m_held.reset();
        }
    }

private:
    struct Hold {
        int ms = 500;
        double tolerance = 12;
    };
    /// The row's press and hold (matrix format 4, `hold`): how long a press
    /// stays put and how far it may move meanwhile. Without one, the touch
    /// screen's values as the matrix gives them (a guess there).
    Hold holdTiming(const QString &input) const
    {
        Hold h;
        for (const QJsonValue &row : m_rows) {
            if (row[u"input"_s].toString() == rowName(input) && row[u"hold"_s].isObject()) {
                h.ms = row[u"hold"_s][u"ms"_s].toInt(h.ms);
                h.tolerance = row[u"hold"_s][u"tolerance"_s].toDouble(h.tolerance);
            }
        }
        return h;
    }

    /// A finger that held a title bar and is still down.
    struct Held {
        uint id = 0;
        QPointF at; ///< Where it was pressed.
        double tolerance = 12;
        QString stroke; ///< Its name in the host (expectStroke).
    };
    void stroke(uint id, double x, double y, bool released)
    {
        if (!m_held || m_held->id != id) {
            return;
        }
        // Within the hold distance it still rests: a pie moved off a screen's
        // edge can have a slice right under it.
        const bool moved = QLineF(m_held->at, QPointF(x, y)).length() > m_held->tolerance;
        m_host->touchStroke(m_held->stroke, QPoint(qRound(x), qRound(y)), moved, released);
        if (released) {
            m_held.reset();
        }
    }

    static QString rowName(const QString &input)
    {
        return input == u"touch"_s ? u"touch-screen"_s : input;
    }
    bool rowHas(const QString &input, const QString &event) const
    {
        for (const QJsonValue &row : m_rows) {
            if (row[u"input"_s].toString() != rowName(input)) {
                continue;
            }
            for (const QJsonValue &b : row[u"bindings"_s].toArray()) {
                if (b[u"intent"_s].toString() == u"summon-context"_s && (event.isEmpty() || b[u"event"_s].toString() == event)) {
                    return true;
                }
            }
        }
        return false;
    }
    bool rowSummonsContext(const QString &input) const
    {
        // Only a row that says so keeps the pie away: KWin's own menu stays
        // closed either way, so an input the matrix has no row for (a
        // controller today; "unknown", when KWin's scripting signal does not
        // say which input asked, src/kwinscript; no matrix at all) opens it.
        const bool known = std::any_of(m_rows.begin(), m_rows.end(), [name = rowName(input)](const QJsonValue &row) {
            return row[u"input"_s].toString() == name;
        });
        return !known || rowHas(input, QString());
    }
    bool rowHolds(const QString &input) const
    {
        return rowHas(input, u"hold"_s);
    }
    /// TICKTOCK_INPUT_MATRIX, else the one tick-tock-input installs, as its
    /// own PieInputArea finds it (defaultMatrixPath() in its
    /// src/renderer/matrixfile.cpp, which is private to its QML module).
    void loadMatrix()
    {
        QString path = qEnvironmentVariable("TICKTOCK_INPUT_MATRIX");
        if (path.isEmpty()) {
            path = QStandardPaths::locate(QStandardPaths::GenericDataLocation, u"tick-tock/input/desktop-release1.json"_s);
        }
        QFile f(path);
        if (f.open(QIODevice::ReadOnly)) {
            m_rows = QJsonDocument::fromJson(f.readAll()).object().value(u"rows"_s).toArray();
        }
        if (m_rows.isEmpty()) {
            qWarning().noquote() << "tick-tock-context-pies: no input matrix" << path << "- a press and hold on a title bar opens nothing";
        }
    }

public:
    /// Opens the pie for `window` at (x, y) whatever the input's matrix row
    /// (the Context slice's fallback), then calls `done` with whether it did.
    /// `stroke`: the held touch that summons it (ContextPieHost::expectStroke).
    /// `input`: what asked for it, where known.
    void open(const QString &window, const QVariantMap &state, double x, double y, std::function<void(bool)> done = {}, const QString &stroke = {},
              const QString &input = {})
    {
        WindowState w;
        w.window = window.toStdString();
        w.title = state.value(u"title"_s).toString().toStdString();
        w.app = state.value(u"app"_s).toString().toStdString();
        w.appId = state.value(u"appId"_s).toString().toStdString();
        // The hub's metadata line names the app as people know it ("Konsole"),
        // as the windows overview does, not by its window class
        // ("org.kde.konsole"; live walk LW-41).
        if (!w.appId.empty()) {
            if (const KService::Ptr service = KService::serviceByDesktopName(QString::fromStdString(std::string(desktopIdStem(w.appId))))) {
                if (!service->name().isEmpty()) {
                    w.app = service->name().toStdString();
                }
            }
        }
        w.maximized = state.value(u"maximized"_s).toBool();
        w.canMaximize = state.value(u"canMaximize"_s, true).toBool();
        w.keepOnTop = state.value(u"keepOnTop"_s).toBool();
        w.canTile = state.value(u"canTile"_s, true).toBool();
        w.canClose = state.value(u"canClose"_s, true).toBool();
        w.canMinimize = state.value(u"canMinimize"_s, true).toBool();
        w.canOpenNewWindow = !w.appId.empty();
        w.onAllDesktops = state.value(u"onAllDesktops"_s).toBool();
        w.fullscreen = state.value(u"fullscreen"_s).toBool();
        w.canFullscreen = state.value(u"canFullscreen"_s, true).toBool();
        w.noBorder = state.value(u"noBorder"_s).toBool();
        w.canNoBorder = state.value(u"canNoBorder"_s, true).toBool();
        w.keepBelow = state.value(u"keepBelow"_s).toBool();
        w.shaded = state.value(u"shaded"_s).toBool();
        w.canShade = state.value(u"canShade"_s).toBool(); // KWin 6.8 has no shading: never sent
        for (const QString &d : state.value(u"desktops"_s).toStringList()) {
            w.desktops.push_back({d.section(u'\t', 0, 0).toStdString(), d.section(u'\t', 1).toStdString()});
        }
        w.currentDesktop = state.value(u"currentDesktop"_s).toString().toStdString();
        for (const QString &o : state.value(u"otherScreens"_s).toStringList()) {
            w.otherScreens.push_back(o.toStdString());
        }
        // Shift held on the right-click (the KWin plugin's "form": "list"):
        // the themed classic list, summoned by a press still held (rule 2.41).
        const bool list = state.value(u"form"_s).toString() == u"list"_s;
        // Two questions, asked at once without blocking, each answered or
        // given up on within groupedTimeoutMs; the pie opens after both.
        struct Asking {
            WindowState w;
            int waiting = 0;
        };
        auto asking = std::make_shared<Asking>();
        asking->w = w;
        const auto answered = [this, asking, x, y, list, done, stroke, input] {
            if (--asking->waiting > 0) {
                return;
            }
            const QString document = QString::fromStdString(windowPieDocument(asking->w, windowLayout()));
            m_host->setSummonInput(input);
            const bool ok = stroke.isEmpty()
                ? m_host->openDocument(document, qRound(x), qRound(y), QLatin1String(zoomkeys::Window), std::nullopt, list, list)
                : m_host->openForStroke(stroke, document, QPoint(qRound(x), qRound(y)), QLatin1String(zoomkeys::Window));
            if (done) {
                done(ok);
            }
        };
        // Ungroup is enabled only for a window in one of tick-tock-windows'
        // custom groups: its Grouped(s) → b, which answers from the program's
        // own copy, without a call into KWin. With no such service, or no
        // answer in time, the window is not grouped.
        const QString service = u"org.ticktock.Windows"_s;
        QDBusMessage m = QDBusMessage::createMethodCall(service, u"/Windows"_s, service, u"Grouped"_s);
        m << window;
        ++asking->waiting;
        auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(m, groupedTimeoutMs), this);
        connect(watcher, &QDBusPendingCallWatcher::finished, this, [asking, answered](QDBusPendingCallWatcher *call) {
            const QDBusPendingReply<bool> reply = *call;
            asking->w.grouped = reply.isValid() && reply.value();
            call->deleteLater();
            answered();
        });
        // The Menu bar item (the maintainer's decision of 2026-12-17): only
        // where the window's app can show and hide its menu bar, which today
        // is a Qt app with the Qt bridge, asked for its bar's state. Other
        // toolkits give no way to do it from outside (docs/window-pie.md).
        const std::pair<QString, QString> found = m_host->bridgeOfWindow(window);
        const QString bridge = found.first;
        const QString caption = found.second;
        if (!bridge.isEmpty()) {
            QDBusMessage q = QDBusMessage::createMethodCall(bridge, u"/QtBridge"_s, u"org.ticktock.QtBridge"_s, u"MenuBarState"_s);
            q << caption;
            ++asking->waiting;
            auto *barWatcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(q, groupedTimeoutMs), this);
            connect(barWatcher, &QDBusPendingCallWatcher::finished, this,
                    [this, asking, answered, window, bridge, caption](QDBusPendingCallWatcher *call) {
                        const QDBusPendingReply<int> reply = *call;
                        const int bar = reply.isValid() ? reply.value() : -1;
                        asking->w.hasMenuBar = bar >= 0;
                        asking->w.menuBarShown = bar == 1;
                        if (bar >= 0) {
                            m_host->offerMenuBar(window, bridge, caption, bar == 1);
                        }
                        call->deleteLater();
                        answered();
                    });
        }
    }

private:

    /// The window pie's arrangement from System Settings.
    static WindowLayout windowLayout()
    {
        return {layoutEntries("window"), layoutEntries("window.move-to")};
    }

    /// How long the window pie waits for Grouped before it opens without it.
    static constexpr int groupedTimeoutMs = 250;

    ContextPieHost *m_host;
    QJsonArray m_rows;
    std::optional<Held> m_held;
    quint64 m_holds = 0;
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
#ifdef TICKTOCK_HAVE_KCRASH
    // Restarted after a crash, as tick-tock-home is (DrKonqi still reports):
    // without it a crash leaves right-click with no pie for the rest of the
    // login. The hooks (the Qt bridge, the KWin plugin) look the name up at
    // each use, so they reach the new run by themselves. KCrash does not
    // restart a run that itself crashes at once (no restart loop).
    // KCrash restarts without end, so after 3 auto-restarts within 60 s the
    // run starts without AutoRestart and the next crash stays down (DrKonqi
    // still reports). The restarts' times are in
    // $XDG_RUNTIME_DIR/tick-tock/tick-tock-context-pies.crashes.
    // The rule is every Tick-Tock program's: the pie engine's shared guard
    // (TickTock::CrashGuard, docs/crashguard.md; audit SH-C2).
    KCrash::initialize();
    if (TickTock::CrashGuard::allowAutoRestart(u"context-pies"_s)) {
        KCrash::setFlags(KCrash::AutoRestart);
    } else {
        qWarning("tick-tock-context-pies: restarted 3 times within 60 s; not restarting after the next crash");
    }
#endif
    QCommandLineParser parser;
    parser.setApplicationDescription(u"Tick-Tock's context pies, opened over D-Bus (org.ticktock.ContextPies)"_s);
    parser.addHelpOption();
    parser.process(app);

    QQmlEngine engine;
    ContextPieHost host(&engine);
    QDBusConnection bus = QDBusConnection::sessionBus();
    // Before the first pie can open (startActivityManager()).
    startActivityManager(bus);
    // After a crash KCrash starts this run while the crashed one still owns
    // the name for a moment: wait for it to go, up to 10 s.
    // Only the D-Bus interface (the Q_SCRIPTABLE slots, docs/dbus-api.md), not
    // the helpers QML calls (Q_INVOKABLE), which ExportAllSlots also exported
    // and logged "Skipped method" for at each pie (live walk LW-31, audit F-10).
    bool registered = bus.registerObject(u"/ContextPies"_s, &host, QDBusConnection::ExportScriptableSlots | QDBusConnection::ExportAllProperties);
    for (int i = 0; registered && !bus.registerService(u"org.ticktock.ContextPies"_s); ++i) {
        registered = i < 49;
        QThread::msleep(200);
    }
    if (!registered) {
        qCritical().noquote() << "cannot take org.ticktock.ContextPies on the session bus:" << bus.lastError().message();
        return 1;
    }
    // The menu-bar pie is a global menu's view: Plasma's appmenu kded module
    // runs its registrar (com.canonical.AppMenu.Registrar), with which apps
    // export their menu bars, only while a menu view owns this name, which
    // is otherwise the global-menu applet's (plasma-workspace appmenu.cpp;
    // audit LW-03). Taken already: that applet is there, and it is enough.
    if (!bus.registerService(u"org.kde.kappmenuview"_s)) {
        qInfo("tick-tock-context-pies: org.kde.kappmenuview is taken (a global-menu applet); apps export their menu bars for it");
    }
    // The window pie for the title bar's context trigger (src/kwinplugin). Another
    // window pie host (tick-tock-windows) may own the name instead.
    WindowPieService windowPie(&host);
    host.openWindowPie = [&windowPie](const QString &window, const QVariantMap &state, QPoint at, std::function<void(bool)> done) {
        windowPie.open(window, state, at.x(), at.y(), std::move(done));
    };
    if (!bus.registerObject(u"/WindowPie"_s, &windowPie, QDBusConnection::ExportScriptableSlots) || !bus.registerService(u"org.ticktock.WindowPie"_s)) {
        qWarning().noquote() << "org.ticktock.WindowPie is taken; the title bar's window pie is another host's";
    }
    return app.exec();
}

#include "main.moc"

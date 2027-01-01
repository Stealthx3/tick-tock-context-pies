// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// contextpies-test-trayapp <log file> watcher: a minimal StatusNotifierWatcher,
// as the session's tray host would run one (KStatusNotifierItem goes out over
// D-Bus only when a watcher with a registered host exists). It writes each
// registered item's D-Bus name to the log.
//
// contextpies-test-trayapp <log file> qmenu: a Qt Widgets window titled
// "TT Qt app" whose right-click runs a QMenu with exec(), the way most Qt apps
// do: Open (file_open), Copy (edit_copy), a checkable Wrap lines (view_wrap),
// a Recent submenu filled only when it is about to show, and Quit
// (file_quit). Logs "chose <objectName>" or "chose none", and "wrap on|off".
// Run with QT_QPA_PLATFORMTHEME=ticktock, its menus go through the Qt bridge.
//
// contextpies-test-trayapp <log file> quick: a Qt Quick window titled "TT
// Quick app" whose right-click opens a Qt Quick Controls Menu with
// popupType Popup.Native: Open, Copy and Quit. Logs "ready", "menu",
// "chose open|copy|quit" and "closed". With QT_QPA_PLATFORMTHEME=ticktock
// the native menu goes through the Qt bridge (src/qtbridge/platformmenu.h).
//
// contextpies-test-trayapp <log file> drop: a Qt Widgets window titled "TT
// Drop app", 900 x 560, with a.txt in an icon view at its top left (a drag
// source) and the folder Target in another icon view at its bottom right. A
// drop there asks, as KIO's drop menu does, a moment later: Move Here
// (drop_move), Copy Here (drop_copy), Link Here (drop_link) and Cancel. A
// right-click elsewhere opens the window's menu: Open (file_open) and Rename
// (file_rename). Logs
// "ready", "target <x>,<y>,<width>,<height>" (the folder's item in the
// window), "dropped on <item>" ("" over empty space) and "chose
// <objectName>" or "chose none"; saves the window's picture beside the log.
//
// contextpies-test-trayapp <log file> window: an ordinary window titled
// "TT Window", for the title bar's window pie.
//
// contextpies-test-trayapp <log file> menubar: a main window titled "TT Menu
// app" with a menu bar: File (Open file_open, Quit file_quit), Edit (Copy
// edit_copy, Paste edit_paste) and View (a checkable Wrap lines, view_wrap).
// Logs "ready", "chose <objectName>" and "wrap on|off". On Wayland, Qt
// exports the menu bar over the appmenu protocol when a global menu
// registrar is on the bus (Plasma's kded appmenu module; no stand-in, audit
// LW-03). Logs "bar shown" and "bar hidden" as its menu bar shows and hides.
// "menubar showaction" adds View > Show Menubar (options_show_menubar,
// checkable, checked), which shows and hides the bar and logs
// "show-menubar action on|off".
//
// contextpies-test-trayapp <log file> table: a stand-in for tick-tock-table's
// org.ticktock.Table on org.kde.plasmashell (/org/ticktock/Table):
// AddLauncher(s app) logs "launcher <app>". Logs "ready".
//
// contextpies-test-trayapp <log file> strokes <app> <file>: a full-screen
// window titled "TT Strokes", a stand-in for what tick-tock-table does with a
// finger (its contextstroke.cpp): held for 500 ms within 12 px on the left
// half it asks for <app>'s pie, on the right half for <file>'s, and passes the
// finger on (ExpectStroke, Stroke, CancelStroke; docs/dbus-api.md). It says any
// of these on its own D-Bus connection when asked: see StrokeWindow::Say.
// Logs "ready", and "touch began", "touch ended" and "touch lost".
//
// contextpies-test-trayapp <log file> dialog <folder>: a file dialog on the
// folder (QFileDialog; under Plasma's theme KDE's KFileWidget), whose first
// file gets a right-click in-process once it shows. Logs "ready", the view
// and item, and "menu asked".
//
// contextpies-test-trayapp <log file> home: a stand-in for tick-tock-home's
// org.ticktock.Home (/Home): SummonAt(i x, i y) logs "summon <x> <y>",
// Search(s text, i x, i y) logs "search <text> <x> <y>". Logs
// "ready".
//
// contextpies-test-trayapp <log file> homewindow: a window as tick-tock-home's
// pie shows one (app id org.ticktock.Home), full screen over everything,
// with a context menu of its own: what ShowContextAt must look past (audit
// LW-02). Logs "ready".
//
// contextpies-test-trayapp <log file> windows: a stand-in for
// tick-tock-windows' org.ticktock.Windows (FakeWindows below). Logs "ready".
//
// contextpies-test-trayapp <log file> newwindow: an ordinary window titled
// "TT New window", for a window that opens while a pie is up. Logs "active"
// and "inactive" as it gains and loses the activation, and "key <name>" for
// each key it gets.
//
// contextpies-test-trayapp <log file> clipboard <text>: a window titled "TT
// Clipboard" that puts <text> on the clipboard once it is active, and keeps
// it there. Logs "copied".
//
// contextpies-test-trayapp <log file> paste: a text field as its own window,
// titled "TT Paste app", with QLineEdit's standard context menu. Logs
// "ready", "paste fired active|inactive" (whether its window had the keyboard
// as Paste ran) and "text <text>" as the field changes.
//
// contextpies-test-trayapp <log file> keyboard: the same text field, titled
// "TT Keyboard app", and a stand-in for KWin's on-screen keyboard
// (/VirtualKeyboard, org.kde.kwin.VirtualKeyboard, as KWin 6.6 has it: no
// `mode`) under the name org.ticktock.test.KWin, at first available, off and
// hidden. Logs "ready", "enabled true|false", "active false", "available
// true|false" as they are set, and "forceActivate focused|unfocused" (whether
// KWin had given the field's window, the app's only one, the keyboard as it was
// asked). With "keyboard 6.7"
// the stand-in has KWin 6.7's `mode` (at first 1) and logs "mode <n>".
//
// contextpies-test-trayapp <log file> long: "Harbor Planner", an app whose
// menus have more than eight entries each (rule 2.21): a right-click menu
// (LongWindow below), a menu bar of nine menus with a long Edit menu, and a
// tray item, ticktock-long-tray, with eleven. Logs "ready", "chose <name>"
// and "<name> on|off" for its check items.
//
// contextpies-test-trayapp <log file> live: a tray app, "Sample Sync", that
// changes its menu while it is open: Open, Sync now, Notifications (a check
// item), Settings, Clear history and "Quit Sample Sync". It does so when
// asked over D-Bus: org.ticktock.TestTray /Test Do(s what), see LiveTray.
// Logs "ready", what is chosen ("open", "sync", "notifications on|off",
// "settings", "clear", "quit") and, when "fast" ends, "changed <times>".
//
// contextpies-test-trayapp <log file> namedquit: a tray app, "Sample Player",
// whose own menu starts with "Quit Sample Player" with no icon, then Open, Exit
// Nodes and Clear history (rule 2.29). Logs "ready", "quit", "open", "nodes"
// and "clear".
//
// contextpies-test-trayapp <log file> first|second: a tray app made the way
// real KDE apps make one (KStatusNotifierItem, whose menu goes out over
// DBusMenu), for the end-to-end test. Its first run has Open, a checkable Mute
// and Settings; its second run builds the menu in another order, without Mute,
// so its DBusMenu ids differ: the pie must keep every slice in its place
// anyway (rule 2.30). KStatusNotifierItem adds the standard Quit. Logs
// "ready", "open", "settings" and "mute on|off".

#include <QApplication>
#include <functional>
#include <memory>
#include <utility>
#include <QContextMenuEvent>
#include <QClipboard>
#include <QCursor>
#include <QIcon>
#include <QKeyEvent>
#include <QKeySequence>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QFile>
#include <QDBusContext>
#include <QDBusObjectPath>
#include <QHash>
#include <QMainWindow>
#include <QMenu>
#include <QAbstractItemView>
#include <QFileDialog>
#include <QItemSelectionModel>
#include <QLabel>
#include <QTimer>
#include <QLineEdit>
#include <QLineF>
#include <QListWidget>
#include <QDropEvent>
#include <QDragMoveEvent>
#include <QPixmap>
#include <QTextBrowser>
#include <QMenuBar>
#include <QQmlApplicationEngine>
#include <QWidget>
#include <QDir>
#include <QTemporaryFile>
#include <QTouchEvent>
#include <QUrl>
#if TICKTOCK_TEST_HAVE_QUICKWIDGETS
#include <QQuickWidget>
#endif

#include <KStatusNotifierItem>

#include <unistd.h>
#include <wayland-client.h>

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

// An image an app shows, with a browser's image menu: Open Image in New Tab,
// Save Image As…, Copy Image. Logs "chose <objectName>" or "chose none".
/// Logs "bar shown" and "bar hidden" as the watched widget shows and hides
/// (the menubar mode's QMenuBar).
class VisibilityLog : public QObject
{
public:
    VisibilityLog(std::function<void(const QByteArray &)> log, QObject *parent)
        : QObject(parent)
        , m_log(std::move(log))
    {
    }

protected:
    bool eventFilter(QObject *watched, QEvent *event) override
    {
        if (event->type() == QEvent::ShowToParent) {
            m_log("bar shown");
        } else if (event->type() == QEvent::HideToParent) {
            m_log("bar hidden");
        }
        return QObject::eventFilter(watched, event);
    }

private:
    std::function<void(const QByteArray &)> m_log;
};

class ImageLabel : public QLabel
{
public:
    explicit ImageLabel(QWidget *parent)
        : QLabel(parent)
    {
        setObjectName(QStringLiteral("image"));
        QPixmap pixmap(100, 60);
        pixmap.fill(Qt::darkCyan);
        setPixmap(pixmap);
    }

protected:
    void contextMenuEvent(QContextMenuEvent *event) override
    {
        QMenu menu;
        const auto add = [&](const char *label, const char *name) {
            menu.addAction(QString::fromUtf8(label))->setObjectName(QString::fromLatin1(name));
        };
        add("Open Image in New Tab", "open-image");
        add("Save Image As\xe2\x80\xa6", "save-image");
        add("Copy Image", "copy-image");
        QAction *chosen = menu.exec(event->globalPos());
        QFile f(window()->property("logPath").toString());
        if (f.open(QIODevice::Append)) {
            f.write("chose " + (chosen ? chosen->objectName().toUtf8() : QByteArray("none")) + '\n');
        }
    }
};

class MenuWindow : public QWidget
{
public:
    explicit MenuWindow(QString logPath)
        : m_log(std::move(logPath))
    {
        setProperty("logPath", m_log); // for the image's own menu (ImageLabel)
        setWindowTitle(QStringLiteral("TT Qt app"));
        resize(600, 400);
        // A focused field at a known place, for menus opened from the
        // keyboard (rule 2.18: at the focused item). Its context menu event
        // goes on to the window, which runs the menu.
        auto *field = new QWidget(this);
        field->setObjectName(QStringLiteral("field"));
        field->setGeometry(200, 120, 120, 40);
        field->setFocusPolicy(Qt::StrongFocus);
        field->setFocus();
        // A text field, for the hollow ring around a text selection (rule
        // 2.32): its own context menu (QLineEdit's) goes through the bridge.
        auto *text = new QLineEdit(QStringLiteral("hello ring"), this);
        text->setObjectName(QStringLiteral("text"));
        text->setGeometry(40, 300, 200, 30);
        // A link, for the link pie (atlas p. 68): QTextBrowser's own menu on
        // it has Copy Link Location.
        auto *browser = new QTextBrowser(this);
        browser->setObjectName(QStringLiteral("browser"));
        browser->setOpenLinks(false);
        browser->setHtml(QStringLiteral("<p style=\"font-size:24pt\"><a href=\"https://ticktock.invalid/\">a link</a></p>"));
        browser->setGeometry(300, 290, 200, 70);
        // An image with its own menu, as a browser or a chat shows one, for
        // the image pie (atlas p. 69).
        auto *image = new ImageLabel(this);
        image->setGeometry(40, 200, 100, 60);
    }
    void log(const QByteArray &line) const
    {
        QFile f(m_log);
        if (f.open(QIODevice::Append)) {
            f.write(line + '\n');
        }
    }

protected:
    void contextMenuEvent(QContextMenuEvent *event) override
    {
        QMenu menu(this);
        const auto named = [](QAction *a, const char *name) {
            a->setObjectName(QString::fromLatin1(name));
            return a;
        };
        named(menu.addAction(QStringLiteral("&Open")), "file_open")->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_O));
        named(menu.addAction(QIcon::fromTheme(QStringLiteral("edit-copy")), QStringLiteral("&Copy")), "edit_copy")
            ->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_C));
        QAction *wrap = named(menu.addAction(QStringLiteral("&Wrap lines")), "view_wrap");
        wrap->setCheckable(true);
        wrap->setChecked(m_wrap);
        QObject::connect(wrap, &QAction::toggled, this, [this](bool on) {
            m_wrap = on;
            log(on ? "wrap on" : "wrap off");
        });
        QMenu *recent = menu.addMenu(QStringLiteral("&Recent"));
        recent->menuAction()->setObjectName(QStringLiteral("file_open_recent"));
        QObject::connect(recent, &QMenu::aboutToShow, recent, [recent] {
            if (recent->isEmpty()) {
                QAction *notes = recent->addAction(QStringLiteral("notes.md"));
                notes->setObjectName(QStringLiteral("recent_notes"));
                notes->setShortcut(QKeySequence(Qt::Key_F2));
                // One more a moment later, with the pie open, as Dolphin's
                // Activities come; only in the first menu.
                static bool late = true;
                if (std::exchange(late, false)) {
                    QTimer::singleShot(700, recent, [recent] {
                        recent->addAction(QStringLiteral("later.md"))->setObjectName(QStringLiteral("recent_later"));
                    });
                }
            }
        });
        menu.addSeparator();
        named(menu.addAction(QIcon::fromTheme(QStringLiteral("application-exit")), QStringLiteral("&Quit")), "file_quit");
        log("menu");
        QAction *chosen = menu.exec(event->globalPos());
        log("chose " + (chosen ? chosen->objectName().toUtf8() : QByteArray("none")));
    }
    // As KDE's main windows do (KMainWindow::keyPressEvent): a Menu key press
    // that nothing took gives the focused widget a context menu event.
    void keyPressEvent(QKeyEvent *event) override
    {
        QWidget *focus = QApplication::focusWidget();
        if (event->key() == Qt::Key_Menu && focus) {
            const QPoint at = focus->rect().center();
            QCoreApplication::postEvent(focus, new QContextMenuEvent(QContextMenuEvent::Keyboard, at, focus->mapToGlobal(at)));
            return;
        }
        QWidget::keyPressEvent(event);
    }

private:
    QString m_log;
    bool m_wrap = false;
};

// Menus of more than eight entries, all made up: name, label and icon.
struct LongEntry {
    const char *name; ///< Null: a separator.
    const char *label = nullptr;
    const char *icon = nullptr;
    QList<const char *> children = {}; ///< Labels of a submenu's entries.
    bool check = false;
};
const QList<LongEntry> longCard{
    {"card_open", "Open", "document-open"},
    {"card_pin", "Pin to top", "window-pin", {}, true},
    {"card_watch", "Watch", "view-visible", {}, true},
    {nullptr},
    {"edit_cut", "Cut", "edit-cut"},
    {"edit_copy", "Copy", "edit-copy"},
    {"card_copy_reference", "Copy reference", "edit-copy"},
    {"edit_paste", "Paste", "edit-paste"},
    {"card_duplicate", "Duplicate", "edit-duplicate"},
    {nullptr},
    {"card_assign", "Assign to", "system-users", {"Crew A", "Crew B", "Night shift"}},
    {"card_label", "Label", "tag", {"Urgent", "Waiting", "Done"}},
    {"card_due", "Due date\xe2\x80\xa6", "view-calendar"},
    {"card_note", "Add note\xe2\x80\xa6", "note"},
    {"card_print", "Print\xe2\x80\xa6", "document-print"},
    {nullptr},
    {"edit_delete", "Delete", "edit-delete"},
};
const QList<LongEntry> longEdit{
    {"edit_undo", "Undo", "edit-undo"},
    {"edit_redo", "Redo", "edit-redo"},
    {nullptr},
    {"edit_cut", "Cut", "edit-cut"},
    {"edit_copy", "Copy", "edit-copy"},
    {"edit_paste", "Paste", "edit-paste"},
    {"edit_paste_plain", "Paste as plain text", "edit-paste"},
    {"edit_delete", "Delete", "edit-delete"},
    {nullptr},
    {"edit_find", "Find\xe2\x80\xa6", "edit-find"},
    {"edit_replace", "Replace\xe2\x80\xa6", "edit-find-replace"},
    {"edit_insert", "Insert", "list-add", {"Date", "Checklist", "Divider"}},
    {"edit_sort", "Sort cards", "view-sort"},
};
const QList<LongEntry> longTray{
    {"tray_show", "Show Harbor Planner", "view-calendar"},
    {"tray_pause", "Pause syncing", "media-playback-pause", {}, true},
    {"tray_sync", "Sync now", "view-refresh"},
    {"tray_recent", "Recent boards", "document-open-recent",
     {"Anchor list", "Berth plan", "Crane rota", "Dock repairs", "Fuel log", "Gate times", "Lighthouse", "Night watch", "Tide table", "Winter stores"}},
    {"tray_account", "Account", "user-identity", {"Switch account", "Sign out"}},
    {"tray_folder", "Open folder", "folder"},
    {nullptr},
    {"tray_updates", "Check for updates\xe2\x80\xa6", "system-software-update"},
    {"tray_help", "Help", "help-contents"},
    {"tray_about", "About", "help-about"},
    {"tray_settings", "Settings\xe2\x80\xa6", "configure"},
    {nullptr},
    {"tray_quit", "Quit", "application-exit"},
};

void fillLong(QMenu *menu, const QList<LongEntry> &entries, const std::function<void(const QByteArray &)> &log)
{
    for (const LongEntry &e : entries) {
        if (!e.name) {
            menu->addSeparator();
            continue;
        }
        const QString label = QString::fromUtf8(e.label);
        const QIcon icon = QIcon::fromTheme(QString::fromLatin1(e.icon));
        if (!e.children.isEmpty()) {
            QMenu *sub = menu->addMenu(icon, label);
            sub->menuAction()->setObjectName(QString::fromLatin1(e.name));
            for (const char *child : e.children) {
                QObject::connect(sub->addAction(QString::fromUtf8(child)), &QAction::triggered, menu, [log, child] {
                    log(QByteArray("chose ") + child);
                });
            }
            continue;
        }
        QAction *a = menu->addAction(icon, label);
        a->setObjectName(QString::fromLatin1(e.name));
        a->setCheckable(e.check);
        if (e.check) {
            QObject::connect(a, &QAction::toggled, menu, [log, name = e.name](bool on) {
                log(QByteArray(name) + (on ? " on" : " off"));
            });
        } else {
            QObject::connect(a, &QAction::triggered, menu, [log, name = e.name] {
                log(QByteArray("chose ") + name);
            });
        }
    }
}

// The window of the "long" mode; a right-click runs its long menu.
class LongWindow : public QMainWindow
{
public:
    explicit LongWindow(std::function<void(const QByteArray &)> log)
        : m_log(std::move(log))
    {
        setWindowTitle(QStringLiteral("Harbor Planner"));
        resize(760, 520);
        for (const char *title : {"&File", "&Edit", "&Selection", "&View", "&Go", "&Boards", "&Tools", "Se&ttings", "&Help"}) {
            QMenu *menu = menuBar()->addMenu(QString::fromLatin1(title));
            if (qstrcmp(title, "&Edit") == 0) {
                fillLong(menu, longEdit, m_log);
            } else {
                menu->addAction(QStringLiteral("First"));
                menu->addAction(QStringLiteral("Second"));
            }
        }
    }

protected:
    void contextMenuEvent(QContextMenuEvent *event) override
    {
        QMenu menu(this);
        fillLong(&menu, longCard, m_log);
        menu.exec(event->globalPos());
        m_log("menu closed");
    }

private:
    std::function<void(const QByteArray &)> m_log;
};

// An ordinary window that logs its activation and its keys.
class NewWindow : public QWidget
{
public:
    explicit NewWindow(QString logPath)
        : m_log(std::move(logPath))
    {
        setWindowTitle(QStringLiteral("TT New window"));
        resize(500, 300);
    }

protected:
    void changeEvent(QEvent *event) override
    {
        if (event->type() == QEvent::ActivationChange) {
            log(isActiveWindow() ? "active" : "inactive");
        }
        QWidget::changeEvent(event);
    }
    void keyPressEvent(QKeyEvent *event) override
    {
        log("key " + QKeySequence(event->key()).toString(QKeySequence::PortableText).toUtf8());
    }

private:
    void log(const QByteArray &line) const
    {
        QFile f(m_log);
        if (f.open(QIODevice::Append)) {
            f.write(line + '\n');
        }
    }
    QString m_log;
};

// The clipboard's owner for the paste case: once its window has the keyboard
// (a Wayland client may set the selection then only), it puts its text on the
// clipboard and stays, as the app that copied does.
class ClipboardWindow : public QWidget
{
public:
    ClipboardWindow(QString logPath, QString text)
        : m_log(std::move(logPath))
        , m_text(std::move(text))
    {
        setWindowTitle(QStringLiteral("TT Clipboard"));
        resize(300, 200);
    }

protected:
    void changeEvent(QEvent *event) override
    {
        if (event->type() == QEvent::ActivationChange && isActiveWindow() && !m_copied) {
            m_copied = true;
            QGuiApplication::clipboard()->setText(m_text);
            QFile f(m_log);
            if (f.open(QIODevice::Append)) {
                f.write("copied\n");
            }
        }
        QWidget::changeEvent(event);
    }

private:
    QString m_log, m_text;
    bool m_copied = false;
};

// A text field with its own context menu (QLineEdit's standard one, shown with
// popup() as QLineEdit does): Paste reads the clipboard when it fires. Logs
// "paste fired active|inactive" as it fires (whether the window had the
// keyboard back then) and "text <text>" as the field changes.
class PasteField : public QLineEdit
{
public:
    explicit PasteField(QString logPath)
        : m_log(std::move(logPath))
    {
        setWindowTitle(QStringLiteral("TT Paste app"));
        resize(600, 300);
        connect(this, &QLineEdit::textChanged, this, [this](const QString &text) {
            log("text " + text.toUtf8());
        });
    }
    void log(const QByteArray &line) const
    {
        QFile f(m_log);
        if (f.open(QIODevice::Append)) {
            f.write(line + '\n');
        }
    }

protected:
    void contextMenuEvent(QContextMenuEvent *event) override
    {
        QMenu *menu = createStandardContextMenu();
        menu->setAttribute(Qt::WA_DeleteOnClose);
        for (QAction *a : menu->actions()) {
            if (a->objectName() == QLatin1String("edit-paste")) {
                connect(a, &QAction::triggered, this, [this] {
                    log(QGuiApplication::focusWindow() == windowHandle() ? "paste fired active" : "paste fired inactive");
                });
            }
        }
        menu->popup(event->globalPos());
    }

private:
    QString m_log;
};

// Whether this app has the keyboard, by KWin's word: wl_keyboard's enter and
// leave, read on a queue of its own. Not QGuiApplication::focusWindow(): on
// `enter` Qt first asks KWin for another answer (wl_display.sync) and changes
// the focus window only once that is read, so a call that comes over D-Bus in
// between would find an app without the keyboard that KWin gave it before.
class KeyboardByKWin
{
public:
    KeyboardByKWin()
    {
        auto *wayland = qGuiApp->nativeInterface<QNativeInterface::QWaylandApplication>();
        if (!wayland) {
            return;
        }
        m_display = wayland->display();
        m_queue = wl_display_create_queue(m_display);
        auto *display = static_cast<wl_display *>(wl_proxy_create_wrapper(m_display));
        wl_proxy_set_queue(reinterpret_cast<wl_proxy *>(display), m_queue);
        wl_registry *registry = wl_display_get_registry(display);
        wl_proxy_wrapper_destroy(display);
        static constexpr wl_registry_listener listener = {
            [](void *self, wl_registry *from, uint32_t name, const char *interface, uint32_t) {
                if (qstrcmp(interface, wl_seat_interface.name) == 0) {
                    static_cast<KeyboardByKWin *>(self)->takeSeat(static_cast<wl_seat *>(wl_registry_bind(from, name, &wl_seat_interface, 1)));
                }
            },
            [](void *, wl_registry *, uint32_t) { },
        };
        wl_registry_add_listener(registry, &listener, this);
        wl_display_roundtrip_queue(m_display, m_queue); // the seat
        here(); // its keyboard
    }
    Q_DISABLE_COPY_MOVE(KeyboardByKWin)

    /// Whether one of this app's windows has it now. The host's call comes over
    /// D-Bus and may be read before what KWin sent earlier; the real KWin, asked
    /// and moving the keyboard itself, has no such gap. The answer to a round
    /// trip comes after all KWin sent before it.
    bool here()
    {
        if (!m_display) {
            return false;
        }
        const wl_keyboard *had = nullptr;
        do { // a keyboard only now made gets its enter with the next answer
            had = m_keyboard;
            wl_display_roundtrip_queue(m_display, m_queue);
        } while (m_keyboard != had);
        return m_here;
    }

private:
    void takeSeat(wl_seat *seat)
    {
        static constexpr wl_seat_listener listener = {
            [](void *self, wl_seat *from, uint32_t capabilities) {
                static_cast<KeyboardByKWin *>(self)->takeKeyboard(from, capabilities & WL_SEAT_CAPABILITY_KEYBOARD);
            },
            nullptr, // name: since version 2
        };
        wl_seat_add_listener(seat, &listener, this);
    }
    void takeKeyboard(wl_seat *seat, bool has)
    {
        static constexpr wl_keyboard_listener listener = {
            [](void *, wl_keyboard *, uint32_t, int32_t keymap, uint32_t) { close(keymap); },
            [](void *self, wl_keyboard *, uint32_t, wl_surface *, wl_array *) { static_cast<KeyboardByKWin *>(self)->m_here = true; }, // enter
            [](void *self, wl_keyboard *, uint32_t, wl_surface *) { static_cast<KeyboardByKWin *>(self)->m_here = false; }, // leave
            [](void *, wl_keyboard *, uint32_t, uint32_t, uint32_t, uint32_t) { }, // key
            [](void *, wl_keyboard *, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t) { }, // modifiers
            nullptr, // repeat_info: since version 4
        };
        if (has && !m_keyboard) {
            m_keyboard = wl_seat_get_keyboard(seat);
            wl_keyboard_add_listener(m_keyboard, &listener, this);
        } else if (!has && m_keyboard) {
            wl_keyboard_destroy(std::exchange(m_keyboard, nullptr));
            m_here = false;
        }
    }

    wl_display *m_display = nullptr;
    wl_event_queue *m_queue = nullptr;
    wl_keyboard *m_keyboard = nullptr;
    bool m_here = false;
};

// A stand-in for KWin's on-screen keyboard (org.kde.kwin.VirtualKeyboard at
// /VirtualKeyboard), as KWin 6.6 has it: `enabled` turns it on and off,
// forceActivate() shows it while it is on, `active` false hides it. The
// session's KWin owns org.kde.KWin, so it goes by another name.
class FakeVirtualKeyboard : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.kde.kwin.VirtualKeyboard")
    Q_PROPERTY(bool available READ available WRITE setAvailable)
    Q_PROPERTY(bool enabled READ enabled WRITE setEnabled)
    Q_PROPERTY(bool active READ active WRITE setActive)
    Q_PROPERTY(bool visible READ visible)

public:
    explicit FakeVirtualKeyboard(QString logPath)
        : m_log(std::move(logPath))
    {
    }
    bool available() const
    {
        return m_available;
    }
    bool enabled() const
    {
        return m_enabled;
    }
    bool active() const
    {
        return m_active;
    }
    bool visible() const
    {
        return m_visible;
    }
    void setAvailable(bool on)
    {
        m_available = on;
        log(on ? "available true" : "available false");
        Q_EMIT availableChanged();
    }
    void setEnabled(bool on)
    {
        m_enabled = on;
        log(on ? "enabled true" : "enabled false");
        if (!on) {
            show(false);
        }
        Q_EMIT enabledChanged();
    }
    void setActive(bool on)
    {
        if (!on) {
            log("active false");
            show(false);
        }
    }

public Q_SLOTS:
    void forceActivate()
    {
        log(m_keyboard.here() ? "forceActivate focused" : "forceActivate unfocused");
        if (shows()) {
            show(true);
        }
    }

Q_SIGNALS:
    void availableChanged();
    void enabledChanged();
    void activeChanged();
    void visibleChanged();

protected:
    /// Whether forceActivate() brings it up: KWin 6.6 while it is on (here
    /// a mouse press is the last input, KWIN_IM_SHOW_ALWAYS as the Tick-Tock
    /// session sets it).
    virtual bool shows() const
    {
        return m_enabled;
    }
    void show(bool on)
    {
        if (m_visible != on) {
            m_active = m_visible = on;
            Q_EMIT activeChanged();
            Q_EMIT visibleChanged();
        }
    }
    void log(const QByteArray &line)
    {
        QFile f(m_log);
        if (f.open(QIODevice::Append)) {
            f.write(line + '\n');
        }
    }
    QString m_log;
    KeyboardByKWin m_keyboard;
    bool m_available = true;

protected:
    bool m_enabled = false;

private:
    bool m_active = false;
    bool m_visible = false;
};

// The same as KWin 6.7 has it: `mode` (0 never, 1 touch and pen, 2 any
// input), at first 1; `enabled` stays on; forceActivate() brings it up only
// in mode 2, as 6.7's after a mouse press. Logs "mode <n>" as it is set.
class FakeVirtualKeyboardWithMode : public FakeVirtualKeyboard
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.kde.kwin.VirtualKeyboard")
    Q_PROPERTY(int mode READ mode WRITE setMode)

public:
    explicit FakeVirtualKeyboardWithMode(QString logPath)
        : FakeVirtualKeyboard(logPath)
        , m_logPath(std::move(logPath))
    {
        m_enabled = true;
    }
    int mode() const
    {
        return m_mode;
    }
    void setMode(int mode)
    {
        m_mode = mode;
        QFile f(m_logPath);
        if (f.open(QIODevice::Append)) {
            f.write("mode " + QByteArray::number(mode) + '\n');
        }
        Q_EMIT modeChanged();
    }

Q_SIGNALS:
    void modeChanged();

protected:
    bool shows() const override
    {
        return m_mode == 2;
    }

private:
    QString m_logPath;
    int m_mode = 1;
};

// A folder view that takes drops anywhere, on its folder or beside it, and
// then asks what to do, a moment later and with exec(), as KIO's drop menu
// does (dropjob.cpp: it first asks what the target is).
class DropView : public QListWidget
{
public:
    DropView(QWidget *parent, std::function<void(const QByteArray &)> log)
        : QListWidget(parent)
        , m_log(std::move(log))
    {
        setViewMode(QListView::IconMode);
        setAcceptDrops(true);
        setDragDropMode(QAbstractItemView::DropOnly);
    }

protected:
    void dragEnterEvent(QDragEnterEvent *event) override
    {
        event->acceptProposedAction();
    }
    void dragMoveEvent(QDragMoveEvent *event) override
    {
        event->acceptProposedAction();
    }
    void dropEvent(QDropEvent *event) override
    {
        event->acceptProposedAction();
        QListWidgetItem *on = itemAt(event->position().toPoint());
        m_log("dropped on " + (on ? on->text().toUtf8() : QByteArray()));
        QTimer::singleShot(150, this, [this] {
            QMenu menu(this);
            const auto add = [&](const QString &label, const char *name) {
                menu.addAction(label)->setObjectName(QString::fromLatin1(name));
            };
            add(QStringLiteral("&Move Here"), "drop_move");
            add(QStringLiteral("&Copy Here"), "drop_copy");
            add(QStringLiteral("&Link Here"), "drop_link");
            menu.addSeparator();
            add(QStringLiteral("C&ancel"), "drop_cancel");
            QAction *chosen = menu.exec(QCursor::pos());
            m_log("chose " + (chosen ? chosen->objectName().toUtf8() : QByteArray("none")));
        });
    }

private:
    std::function<void(const QByteArray &)> m_log;
};

class DropWindow : public QWidget
{
public:
    explicit DropWindow(QString logPath)
        : m_log(std::move(logPath))
    {
        setWindowTitle(QStringLiteral("TT Drop app"));
        resize(900, 560);
        auto *source = new QListWidget(this);
        source->setObjectName(QStringLiteral("source"));
        source->setViewMode(QListView::IconMode);
        source->setDragEnabled(true);
        source->setDragDropMode(QAbstractItemView::DragOnly);
        source->setGeometry(20, 20, 240, 160);
        auto *file = new QListWidgetItem(QIcon::fromTheme(QStringLiteral("text-plain")), QStringLiteral("a.txt"), source);
        source->setCurrentItem(file);
        source->setFocus();
        m_target = new DropView(this, [this](const QByteArray &line) {
            log(line);
        });
        m_target->setObjectName(QStringLiteral("target"));
        m_target->setGeometry(560, 340, 320, 200);
        new QListWidgetItem(QIcon::fromTheme(QStringLiteral("folder")), QStringLiteral("Target"), m_target);
    }
    void log(const QByteArray &line) const
    {
        QFile f(m_log);
        if (f.open(QIODevice::Append)) {
            f.write(line + '\n');
        }
    }
    /// The folder's item, in the window's coordinates.
    QRect targetItem() const
    {
        const QRect r = m_target->visualItemRect(m_target->item(0));
        return QRect(m_target->viewport()->mapTo(this, r.topLeft()), r.size());
    }

protected:
    // A right-click on a.txt: its own menu, as a file manager's item menu.
    void contextMenuEvent(QContextMenuEvent *event) override
    {
        QMenu menu(this);
        menu.addAction(QStringLiteral("&Open"))->setObjectName(QStringLiteral("file_open"));
        menu.addAction(QStringLiteral("&Rename"))->setObjectName(QStringLiteral("file_rename"));
        QAction *chosen = menu.exec(event->globalPos());
        log("chose " + (chosen ? chosen->objectName().toUtf8() : QByteArray("none")));
    }

private:
    QString m_log;
    DropView *m_target = nullptr;
};

// A stand-in for tick-tock-windows' org.ticktock.Windows: Grouped(s) → b
// (its docs/dbus-api.md) says only "{tt-grouped}" (braces optional) is in a
// custom group; RunAction logs the action's type. Logs "grouped <window>".
class FakeWindows : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.ticktock.Windows")

public:
    explicit FakeWindows(QString logPath)
        : m_log(std::move(logPath))
    {
    }

public Q_SLOTS:
    bool Grouped(const QString &window)
    {
        log("grouped " + window.toUtf8());
        QString id = window;
        id.remove(QLatin1Char('{')).remove(QLatin1Char('}'));
        return id == QLatin1String("tt-grouped");
    }
    void RunAction(const QString &json)
    {
        log("action " + json.toUtf8());
    }

private:
    void log(const QByteArray &line)
    {
        QFile f(m_log);
        if (f.open(QIODevice::Append)) {
            f.write(line + '\n');
        }
    }
    QString m_log;
};

// The Table's side of a finger's stroke through a context pie (mode strokes).
class StrokeWindow : public QWidget
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.ticktock.TestStrokes")

public:
    StrokeWindow(QString logPath, QString app, QString file)
        : m_log(std::move(logPath))
        , m_app(std::move(app))
        , m_file(std::move(file))
    {
        setWindowTitle(QStringLiteral("TT Strokes"));
        setAttribute(Qt::WA_AcceptTouchEvents);
        m_hold.setSingleShot(true);
        m_hold.setInterval(500);
        connect(&m_hold, &QTimer::timeout, this, &StrokeWindow::held);
    }
    void log(const QByteArray &line) const
    {
        QFile f(m_log);
        if (f.open(QIODevice::Append)) {
            f.write(line + '\n');
        }
    }

public Q_SLOTS:
    /// Calls to context pies, separated by ";", sent at once and in order:
    /// "expect NAME X Y", "launcher APP X Y", "file PATH X Y W H" (the
    /// icon; PATH "-" for no file), "stroke NAME X Y MOVED RELEASED" and
    /// "cancel NAME CLOSE" (0 or 1).
    Q_SCRIPTABLE void Say(const QString &calls)
    {
        for (const QString &call : calls.split(QLatin1Char(';'), Qt::SkipEmptyParts)) {
            const QStringList w = call.split(QLatin1Char(' '), Qt::SkipEmptyParts);
            const auto n = [&w](int i) {
                return w.value(i).toInt();
            };
            const QString what = w.value(0);
            if (what == QLatin1String("expect")) {
                send("ExpectStroke", {w.value(1), n(2), n(3)});
            } else if (what == QLatin1String("launcher")) {
                send("ShowLauncherActions", {w.value(1), n(2), n(3)});
            } else if (what == QLatin1String("file")) {
                send("ShowFileActionsAround", {w.value(1) == QLatin1String("-") ? QStringList() : QStringList{QUrl::fromLocalFile(w.value(1)).toString()}, n(2), n(3), n(4), n(5)});
            } else if (what == QLatin1String("stroke")) {
                send("Stroke", {w.value(1), n(2), n(3), n(4) != 0, n(5) != 0});
            } else if (what == QLatin1String("cancel")) {
                send("CancelStroke", {w.value(1), n(2) != 0});
            }
        }
    }

protected:
    bool event(QEvent *event) override
    {
        switch (event->type()) {
        case QEvent::TouchBegin:
        case QEvent::TouchUpdate:
        case QEvent::TouchEnd: {
            const auto *touch = static_cast<QTouchEvent *>(event);
            const QPoint at = touch->points().first().position().toPoint();
            if (event->type() == QEvent::TouchBegin) {
                log("touch began");
                m_press = at;
                m_moved = false;
                m_hold.start();
            }
            m_moved = m_moved || QLineF(at, m_press).length() > 12;
            if (touch->pointCount() > 1) {
                end(); // a second finger on this window
            } else if (m_hold.isActive()) {
                if (m_moved || event->type() == QEvent::TouchEnd) {
                    m_hold.stop();
                }
            } else if (!m_stroke.isEmpty() && (m_moved || event->type() == QEvent::TouchEnd)) {
                send("Stroke", {m_stroke, at.x(), at.y(), m_moved, event->type() == QEvent::TouchEnd});
            }
            if (event->type() == QEvent::TouchEnd) {
                log("touch ended");
                m_stroke.clear();
            }
            event->accept();
            return true;
        }
        case QEvent::TouchCancel:
            log("touch lost");
            end();
            return true;
        default:
            return QWidget::event(event);
        }
    }

private:
    void held()
    {
        m_stroke = QStringLiteral("table/%1").arg(++m_strokes);
        send("ExpectStroke", {m_stroke, m_press.x(), m_press.y()});
        if (m_press.x() < width() / 2) {
            send("ShowLauncherActions", {m_app, m_press.x(), m_press.y()});
        } else {
            send("ShowFileActionsAround", {QStringList{QUrl::fromLocalFile(m_file).toString()}, m_press.x() - 32, m_press.y() - 32, 64, 64});
        }
    }
    void end()
    {
        m_hold.stop();
        if (!m_stroke.isEmpty()) {
            send("CancelStroke", {m_stroke, false});
            m_stroke.clear();
        }
    }
    static void send(const char *method, const QVariantList &arguments)
    {
        QDBusMessage call = QDBusMessage::createMethodCall(QStringLiteral("org.ticktock.ContextPies"), QStringLiteral("/ContextPies"),
                                                           QStringLiteral("org.ticktock.ContextPies"), QString::fromLatin1(method));
        call.setArguments(arguments);
        QDBusConnection::sessionBus().send(call);
    }
    QString m_log, m_app, m_file, m_stroke;
    QTimer m_hold;
    QPoint m_press;
    bool m_moved = false;
    int m_strokes = 0;
};

// A stand-in for tick-tock-table's org.ticktock.Table on plasmashell:
// AddLauncher(s app) logs "launcher <app>".
class FakeTable : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.ticktock.Table")

public:
    explicit FakeTable(QString logPath)
        : m_log(std::move(logPath))
    {
    }

public Q_SLOTS:
    bool ShowWidgetPie(const QString &app)
    {
        QFile f(m_log);
        if (f.open(QIODevice::Append)) {
            f.write("widgetpie " + app.toUtf8() + '\n');
        }
        return true;
    }
    bool AddLauncher(const QString &app)
    {
        QFile f(m_log);
        if (f.open(QIODevice::Append)) {
            f.write("launcher " + app.toUtf8() + '\n');
        }
        return true;
    }

private:
    QString m_log;
};

// A stand-in for tick-tock-home's org.ticktock.Home: the home pie's SummonAt.
class FakeHome : public QObject, protected QDBusContext
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.ticktock.Home")

public:
    explicit FakeHome(QString logPath)
        : m_log(std::move(logPath))
    {
    }

public Q_SLOTS:
    void SummonAt(int x, int y)
    {
        QFile f(m_log);
        if (f.open(QIODevice::Append)) {
            f.write("summon " + QByteArray::number(x) + ' ' + QByteArray::number(y) + '\n');
        }
    }
    // In the context pie's place: as the real one, the answer comes only once
    // it is on the screen, here well after the context pie has folded. "gone"
    // as the target: home does not open.
    bool SwapFromContext(int x, int y, const QString &target, int foldMs)
    {
        QFile f(m_log);
        if (f.open(QIODevice::Append)) {
            f.write("swap " + QByteArray::number(x) + ' ' + QByteArray::number(y) + ' ' + QByteArray::number(foldMs) + ' ' + target.toUtf8() + '\n');
        }
        if (QFile::exists(m_log + QStringLiteral(".refuse"))) {
            return false;
        }
        const bool ok = SummonFromContext(x, y, target);
        setDelayedReply(true);
        QTimer::singleShot(1500, this, [asked = message(), bus = connection(), ok] {
            bus.send(asked.createReply(ok));
        });
        return ok;
    }
    // As the real home pie: it takes over as the active pie, so the context
    // pie closes; Done() releases it.
    bool SummonFromContext(int x, int y, const QString &target)
    {
        QDBusConnection bus = QDBusConnection::sessionBus();
        bus.interface()->registerService(QStringLiteral("org.ticktock.ActivePie"), QDBusConnectionInterface::ReplaceExistingService,
                                         QDBusConnectionInterface::AllowReplacement);
        QFile f(m_log);
        if (f.open(QIODevice::Append)) {
            f.write("from " + QByteArray::number(x) + ' ' + QByteArray::number(y) + ' ' + target.toUtf8() + '\n');
        }
        return true;
    }
    void Done()
    {
        QDBusConnection::sessionBus().interface()->unregisterService(QStringLiteral("org.ticktock.ActivePie"));
    }
    bool Search(const QString &text, int x, int y)
    {
        QFile f(m_log);
        if (f.open(QIODevice::Append)) {
            f.write("search " + text.toUtf8() + ' ' + QByteArray::number(x) + ' ' + QByteArray::number(y) + '\n');
        }
        return true;
    }
    /// home-search#80: the app pie opened from a search row closed with Esc;
    /// logs "return to search".
    bool ReturnToSearch()
    {
        QFile f(m_log);
        if (f.open(QIODevice::Append)) {
            f.write("return to search\n");
        }
        return true;
    }

private:
    QString m_log;
};

/// The menu of "live", changed as asked:
///   label   Sync now says "Sync 3 files"
///   state   Notifications is on, Settings is off (disabled)
///   swap    Settings goes, "Pair a device" comes
///   rename  Quit and Clear history say something else
///   fast    Sync now counts up, a hundred times a second
///   still   and stops
class LiveTray : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.ticktock.TestTray")

public:
    LiveTray(QMenu *menu, std::function<void(const QByteArray &)> log)
        : m_menu(menu)
        , m_log(std::move(log))
    {
        const auto add = [this](const QString &label, const QByteArray &line) {
            QAction *a = m_menu->addAction(label);
            connect(a, &QAction::triggered, this, [this, line] {
                m_log(line);
            });
            return a;
        };
        add(QStringLiteral("Open"), "open");
        m_sync = add(QStringLiteral("Sync now"), "sync");
        m_notifications = m_menu->addAction(QStringLiteral("Notifications"));
        m_notifications->setCheckable(true);
        connect(m_notifications, &QAction::toggled, this, [this](bool on) {
            m_log(on ? "notifications on" : "notifications off");
        });
        m_settings = add(QStringLiteral("Settings"), "settings");
        m_clear = add(QStringLiteral("Clear history"), "clear");
        m_quit = add(QStringLiteral("Quit Sample Sync"), "quit");
        m_fast.setInterval(10);
        connect(&m_fast, &QTimer::timeout, this, [this] {
            m_sync->setText(QStringLiteral("Sync %1").arg(++m_count));
        });
    }

public Q_SLOTS:
    void Do(const QString &what)
    {
        if (what == QLatin1String("label")) {
            m_sync->setText(QStringLiteral("Sync 3 files"));
        } else if (what == QLatin1String("state")) {
            m_notifications->setChecked(true);
            m_settings->setEnabled(false);
        } else if (what == QLatin1String("swap")) {
            m_menu->removeAction(m_settings);
            m_menu->insertAction(m_clear, new QAction(QStringLiteral("Pair a device"), m_menu));
        } else if (what == QLatin1String("rename")) {
            m_clear->setText(QStringLiteral("History, 12 entries"));
            m_quit->setText(QStringLiteral("Finishing 2 uploads"));
        } else if (what == QLatin1String("fast")) {
            m_fast.start();
        } else if (what == QLatin1String("still")) {
            m_fast.stop();
            m_log("changed " + QByteArray::number(m_count));
        }
    }

private:
    QMenu *m_menu;
    std::function<void(const QByteArray &)> m_log;
    QAction *m_sync, *m_notifications, *m_settings, *m_clear, *m_quit;
    QTimer m_fast;
    int m_count = 0;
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
    if (qstrcmp(argv[2], "windows") == 0) {
        FakeWindows windows(logPath);
        QDBusConnection bus = QDBusConnection::sessionBus();
        if (!bus.registerObject(QStringLiteral("/Windows"), &windows, QDBusConnection::ExportAllSlots)
            || !bus.registerService(QStringLiteral("org.ticktock.Windows"))) {
            return 1;
        }
        QFile f(logPath);
        if (f.open(QIODevice::Append)) {
            f.write("ready\n");
        }
        return app.exec();
    }
    if (qstrcmp(argv[2], "qmenu") == 0) {
        MenuWindow window(logPath);
        window.show();
        window.log("ready");
        return app.exec();
    }
    if (qstrcmp(argv[2], "drop") == 0) {
        DropWindow window(logPath);
        window.show();
        QTimer::singleShot(300, &window, [&window, logPath] {
            const QRect r = window.targetItem();
            window.log(QStringLiteral("target %1,%2,%3,%4").arg(r.x()).arg(r.y()).arg(r.width()).arg(r.height()).toUtf8());
            window.grab().save(logPath + QStringLiteral(".png")); // for pictures of the test
            window.log("ready");
        });
        return app.exec();
    }
    if (qstrcmp(argv[2], "quick") == 0) {
        // QML's console.log("tt: …") lines go to the log.
        static QString quickLog = logPath;
        qInstallMessageHandler([](QtMsgType, const QMessageLogContext &, const QString &message) {
            if (message.startsWith(QLatin1String("tt: "))) {
                QFile f(quickLog);
                if (f.open(QIODevice::Append)) {
                    f.write(message.mid(4).toUtf8() + '\n');
                }
            } else {
                fprintf(stderr, "%s\n", qPrintable(message));
            }
        });
        QQmlApplicationEngine engine;
        engine.loadData(R"(
import QtQuick
import QtQuick.Controls
ApplicationWindow {
    title: "TT Quick app"
    width: 600
    height: 400
    visible: true
    Menu {
        id: menu
        popupType: Popup.Native
        MenuItem { text: "Open"; onTriggered: console.log("tt: chose open") }
        MenuItem { text: "Copy"; icon.name: "edit-copy"; onTriggered: console.log("tt: chose copy") }
        MenuSeparator {}
        MenuItem { text: "Quit"; icon.name: "application-exit"; onTriggered: console.log("tt: chose quit") }
        onClosed: console.log("tt: closed")
    }
    // Drawn in the window (Popup.Item, the default), as Kirigami's and
    // Plasma's text field menus are: the bridge opens it as a pie too.
    // Its own window (Popup.Window), as Plasma's style shows menus on Wayland.
    Menu {
        id: windowMenu
        popupType: Popup.Window
        MenuItem { text: "Rename"; onTriggered: console.log("tt: chose rename") }
        MenuItem { text: "Remove"; onTriggered: console.log("tt: chose remove") }
        onClosed: console.log("tt: window menu closed")
        onAboutToShow: console.log("tt: window menu shows")
    }
    Menu {
        id: itemMenu
        MenuItem { text: "Paste"; icon.name: "edit-paste"; onTriggered: console.log("tt: chose paste") }
        MenuItem { text: "Select All"; onTriggered: console.log("tt: chose select-all") }
        onClosed: console.log("tt: item menu closed")
    }
    TapHandler {
        acceptedButtons: Qt.RightButton
        onTapped: (eventPoint) => {
            if (eventPoint.position.x >= 450 && eventPoint.position.y < 300) {
                console.log("tt: window menu")
                windowMenu.popup()
            } else if (eventPoint.position.y >= 300) {
                console.log("tt: item menu")
                itemMenu.popup()
            } else {
                console.log("tt: menu")
                menu.popup()
            }
        }
    }
    Component.onCompleted: console.log("tt: ready")
}
)");
        if (engine.rootObjects().isEmpty()) {
            return 1;
        }
        return app.exec();
    }
#if TICKTOCK_TEST_HAVE_QUICKWIDGETS
    if (qstrcmp(argv[2], "quickwidget") == 0) {
        // A Qt Widgets window whose content is a QQuickWidget, as System
        // Settings' sidebar (with its search field's menu) is: a Qt Quick
        // Controls Menu drawn in the scene (Popup.Item) on a right-click.
        static QString quickLog = logPath;
        qInstallMessageHandler([](QtMsgType, const QMessageLogContext &, const QString &message) {
            if (message.startsWith(QLatin1String("tt: "))) {
                QFile f(quickLog);
                if (f.open(QIODevice::Append)) {
                    f.write(message.mid(4).toUtf8() + '\n');
                }
            } else {
                fprintf(stderr, "%s\n", qPrintable(message));
            }
        });
        QWidget window;
        window.setWindowTitle(QStringLiteral("TT Quick widget"));
        window.resize(600, 400);
        auto *view = new QQuickWidget(&window);
        view->setResizeMode(QQuickWidget::SizeRootObjectToView);
        view->setGeometry(0, 0, 600, 400);
        QTemporaryFile qml(QDir::tempPath() + QStringLiteral("/tt-quickwidget-XXXXXX.qml"));
        qml.open();
        qml.write(R"(
import QtQuick
import QtQuick.Controls
Rectangle {
    color: "white"
    Menu {
        id: menu
        MenuItem { text: "Cut"; onTriggered: console.log("tt: chose cut") }
        MenuItem { text: "Copy"; icon.name: "edit-copy"; onTriggered: console.log("tt: chose copy") }
        onClosed: console.log("tt: closed")
    }
    TapHandler {
        acceptedButtons: Qt.RightButton
        onTapped: { console.log("tt: menu"); menu.popup() }
    }
}
)");
        qml.flush();
        view->setSource(QUrl::fromLocalFile(qml.fileName()));
        window.show();
        QTimer::singleShot(500, &window, [logPath] {
            QFile f(logPath);
            if (f.open(QIODevice::Append)) {
                f.write("ready\n");
            }
        });
        return app.exec();
    }
#endif
    if (qstrcmp(argv[2], "table") == 0) {
        FakeTable table(logPath);
        QDBusConnection bus = QDBusConnection::sessionBus();
        if (!bus.registerObject(QStringLiteral("/org/ticktock/Table"), &table, QDBusConnection::ExportAllSlots)
            || !bus.registerService(QStringLiteral("org.kde.plasmashell"))) {
            return 1;
        }
        QFile f(logPath);
        if (f.open(QIODevice::Append)) {
            f.write("ready\n");
        }
        return app.exec();
    }
    if (qstrcmp(argv[2], "strokes") == 0 && argc > 4) {
        StrokeWindow window(logPath, QString::fromLocal8Bit(argv[3]), QString::fromLocal8Bit(argv[4]));
        QDBusConnection bus = QDBusConnection::sessionBus();
        if (!bus.registerObject(QStringLiteral("/Strokes"), &window, QDBusConnection::ExportScriptableSlots)
            || !bus.registerService(QStringLiteral("org.ticktock.TestStrokes"))) {
            return 1;
        }
        window.showFullScreen();
        QTimer::singleShot(800, &window, [&window] {
            window.log("ready");
        });
        return app.exec();
    }
    if (qstrcmp(argv[2], "dialog") == 0 && argc > 3) {
        // A file dialog on the folder argv[3], as apps open one (QFileDialog;
        // under Plasma's theme, KDE's KFileWidget). Once it shows, its first
        // file is selected and its view gets a right-click there, in this
        // process, so the item menu goes through the bridge as any other.
        // Logs "ready" and "menu asked".
        const QString logPath2 = logPath;
        QFileDialog dialog(nullptr, QStringLiteral("TT Open"), QString::fromLocal8Bit(argv[3]));
        // The theme's own dialog (KDE's) is a window of its own, so look in
        // every window, until the folder has loaded (at most 10 s).
        auto *poll = new QTimer(&dialog);
        int tries = 0;
        QObject::connect(poll, &QTimer::timeout, &dialog, [poll, &tries, logPath2] {
            QFile f(logPath2);
            f.open(QIODevice::Append);
            const QWidgetList tops = QApplication::topLevelWidgets();
            for (QWidget *top : tops) {
                const QList<QAbstractItemView *> views = top->findChildren<QAbstractItemView *>();
                for (QAbstractItemView *view : views) {
                    // The folder's view, not the Places panel beside it.
                    if (!view->isVisible() || !view->model() || view->model()->rowCount(view->rootIndex()) == 0
                        || QByteArray(view->metaObject()->className()).contains("Places")) {
                        continue;
                    }
                    const QModelIndex first = view->model()->index(0, 0, view->rootIndex());
                    view->setFocus();
                    view->setCurrentIndex(first);
                    view->selectionModel()->select(first, QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
                    const QPoint at = view->visualRect(first).center();
                    f.write("view " + QByteArray(view->metaObject()->className()) + " item " + first.data().toString().toUtf8() + '\n');
                    f.flush();
                    QCoreApplication::postEvent(view->viewport(),
                                                new QContextMenuEvent(QContextMenuEvent::Mouse, at, view->viewport()->mapToGlobal(at)));
                    f.write("menu asked\n");
                    poll->stop();
                    return;
                }
            }
            if (++tries >= 20) {
                f.write("no view\n");
                poll->stop();
            }
        });
        poll->start(500);
        QFile f(logPath);
        if (f.open(QIODevice::Append)) {
            f.write("ready\n");
        }
        dialog.exec();
        return 0;
    }
    if (qstrcmp(argv[2], "homewindow") == 0) {
        QGuiApplication::setDesktopFileName(QStringLiteral("org.ticktock.Home"));
        QWidget window;
        window.setWindowTitle(QStringLiteral("TT Home pie"));
        window.setContextMenuPolicy(Qt::CustomContextMenu);
        QObject::connect(&window, &QWidget::customContextMenuRequested, &window, [&window, logPath] {
            QFile f(logPath);
            if (f.open(QIODevice::Append)) {
                f.write("home window menu\n");
            }
            QMenu menu;
            menu.addAction(QStringLiteral("Home window item"))->setObjectName(QStringLiteral("home_item"));
            menu.exec(QCursor::pos());
        });
        window.showFullScreen();
        QTimer::singleShot(500, &window, [logPath] {
            QFile f(logPath);
            if (f.open(QIODevice::Append)) {
                f.write("ready\n");
            }
        });
        return app.exec();
    }
    if (qstrcmp(argv[2], "home") == 0) {
        FakeHome home(logPath);
        QDBusConnection bus = QDBusConnection::sessionBus();
        if (!bus.registerObject(QStringLiteral("/Home"), &home, QDBusConnection::ExportAllSlots) || !bus.registerService(QStringLiteral("org.ticktock.Home"))) {
            return 1;
        }
        QFile f(logPath);
        if (f.open(QIODevice::Append)) {
            f.write("ready\n");
        }
        return app.exec();
    }
    if (qstrcmp(argv[2], "menubar") == 0) {
        const auto log = [logPath](const QByteArray &line) {
            QFile f(logPath);
            if (f.open(QIODevice::Append)) {
                f.write(line + '\n');
            }
        };
        QMainWindow window;
        window.setWindowTitle(QStringLiteral("TT Menu app"));
        const auto add = [&](QMenu *menu, const char *label, const char *name) {
            QAction *a = menu->addAction(QString::fromLatin1(label));
            a->setObjectName(QString::fromLatin1(name));
            QObject::connect(a, &QAction::triggered, [log, name] {
                log(QByteArray("chose ") + name);
            });
            return a;
        };
        QMenu *file = window.menuBar()->addMenu(QStringLiteral("&File"));
        add(file, "&Open", "file_open");
        add(file, "&Quit", "file_quit");
        QMenu *edit = window.menuBar()->addMenu(QStringLiteral("&Edit"));
        add(edit, "&Copy", "edit_copy");
        add(edit, "&Paste", "edit_paste");
        QMenu *view = window.menuBar()->addMenu(QStringLiteral("&View"));
        QAction *wrap = view->addAction(QStringLiteral("&Wrap lines"));
        wrap->setObjectName(QStringLiteral("view_wrap"));
        wrap->setCheckable(true);
        QObject::connect(wrap, &QAction::toggled, [log](bool on) {
            log(on ? "wrap on" : "wrap off");
        });
        // "menubar showaction": the app's own Show Menubar toggle, as
        // KStandardAction::ShowMenubar names it, which the Qt bridge uses so
        // the app remembers the choice.
        if (argc > 3 && qstrcmp(argv[3], "showaction") == 0) {
            QAction *show = view->addAction(QStringLiteral("Show &Menubar"));
            show->setObjectName(QStringLiteral("options_show_menubar"));
            show->setCheckable(true);
            show->setChecked(true);
            QMenuBar *bar = window.menuBar();
            QObject::connect(show, &QAction::toggled, [log, bar](bool on) {
                log(on ? "show-menubar action on" : "show-menubar action off");
                bar->setVisible(on);
            });
        }
        window.menuBar()->installEventFilter(new VisibilityLog(log, &window));
        window.resize(600, 400);
        window.show();
        log(window.menuBar()->isNativeMenuBar() ? "ready native" : "ready");
        return app.exec();
    }
    if (qstrcmp(argv[2], "long") == 0) {
        const auto log = [logPath](const QByteArray &line) {
            QFile f(logPath);
            if (f.open(QIODevice::Append)) {
                f.write(line + '\n');
            }
        };
        // "long window" and "long tray": only the one or the other.
        const char *only = argc > 3 ? argv[3] : "";
        LongWindow window(log);
        if (qstrcmp(only, "tray") != 0) {
            window.show();
        }
        if (qstrcmp(only, "window") == 0) {
            log("ready");
            return app.exec();
        }
        KStatusNotifierItem item(QStringLiteral("ticktock-long-tray"));
        item.setStandardActionsEnabled(false); // its own Quit, which only logs
        item.setTitle(QStringLiteral("Harbor Planner"));
        item.setIconByName(QStringLiteral("view-calendar"));
        item.setCategory(KStatusNotifierItem::ApplicationStatus);
        item.setStatus(KStatusNotifierItem::Active);
        auto *menu = new QMenu;
        fillLong(menu, longTray, log);
        item.setContextMenu(menu);
        log("ready");
        return app.exec();
    }
    if (qstrcmp(argv[2], "newwindow") == 0) {
        NewWindow window(logPath);
        window.show();
        return app.exec();
    }
    if (qstrcmp(argv[2], "clipboard") == 0 && argc > 3) {
        ClipboardWindow window(logPath, QString::fromLocal8Bit(argv[3]));
        window.show();
        return app.exec();
    }
    if (qstrcmp(argv[2], "paste") == 0) {
        PasteField field(logPath);
        field.show();
        field.log("ready");
        return app.exec();
    }
    if (qstrcmp(argv[2], "keyboard") == 0) {
        PasteField field(logPath);
        field.setWindowTitle(QStringLiteral("TT Keyboard app"));
        // "keyboard 6.7": KWin 6.7's shape, with `mode`.
        const bool withMode = argc > 3 && qstrcmp(argv[3], "6.7") == 0;
        std::unique_ptr<FakeVirtualKeyboard> keyboard(withMode ? new FakeVirtualKeyboardWithMode(logPath) : new FakeVirtualKeyboard(logPath));
        QDBusConnection bus = QDBusConnection::sessionBus();
        if (!bus.registerObject(QStringLiteral("/VirtualKeyboard"), keyboard.get(), QDBusConnection::ExportAllContents)
            || !bus.registerService(QStringLiteral("org.ticktock.test.KWin"))) {
            return 1;
        }
        field.show();
        field.log("ready");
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
    const bool live = qstrcmp(argv[2], "live") == 0;
    const bool namedQuit = qstrcmp(argv[2], "namedquit") == 0;
    const auto log = [logPath](const QByteArray &line) {
        QFile f(logPath);
        if (f.open(QIODevice::Append)) {
            f.write(line + '\n');
        }
    };
    KStatusNotifierItem item(live ? QStringLiteral("ticktock-test-tray-live")
                                  : namedQuit ? QStringLiteral("ticktock-test-tray-quit")
                                              : QStringLiteral("ticktock-test-tray"));
    item.setTitle(live ? QStringLiteral("Sample Sync") : namedQuit ? QStringLiteral("Sample Player") : QStringLiteral("Test tray"));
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
    std::unique_ptr<LiveTray> liveTray;
    if (live) {
        item.setStandardActionsEnabled(false); // its own Quit, which only logs
        liveTray = std::make_unique<LiveTray>(menu, log);
        QDBusConnection::sessionBus().registerObject(QStringLiteral("/Test"), liveTray.get(), QDBusConnection::ExportAllSlots);
        QDBusConnection::sessionBus().registerService(QStringLiteral("org.ticktock.TestTray"));
    } else if (namedQuit) {
        item.setStandardActionsEnabled(false); // its own Quit only
        QObject::connect(menu->addAction(QStringLiteral("Quit Sample Player")), &QAction::triggered, [&] {
            log("quit");
        });
        addOpen();
        QObject::connect(menu->addAction(QIcon::fromTheme(QStringLiteral("globe")), QStringLiteral("Exit Nodes")), &QAction::triggered, [&] {
            log("nodes");
        });
        QObject::connect(menu->addAction(QStringLiteral("Clear history")), &QAction::triggered, [&] {
            log("clear");
        });
    } else if (second) {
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

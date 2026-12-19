// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The readers (host layer) without D-Bus: a DBusMenu layout and a QMenu read
// into source menus and translated, with ids from labels and object names,
// refs that find the item again, radio groups, late submenus and the default
// action.

#include "check.h"

#include <menureaders.h>
#include <quitwords.h>

#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QDir>
#include <QDBusConnection>
#include <QFile>
#include <QFileInfo>
#include <QLibraryInfo>
#include <QMenu>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QUrl>

#include <KService>
#include <KServiceAction>

#include <map>

#include <slotmemory.h>

#include <thread>

using namespace ticktock::contextpies;
using namespace Qt::StringLiterals;

namespace
{
DBusMenuNode node(int id, QVariantMap props, QList<DBusMenuNode> children = {})
{
    return {id, std::move(props), std::move(children)};
}

std::vector<std::string> ids(const Slice &s)
{
    std::vector<std::string> out;
    for (const auto &i : s.items) {
        out.push_back(i.id);
    }
    return out;
}

void dbusMenu()
{
    // A tray app's menu as KStatusNotifierItem exports it.
    const DBusMenuNode root = node(0, {}, {
        node(7, {{u"label"_s, u"_Open"_s}}),
        node(9, {{u"label"_s, u"Mute"_s}, {u"toggle-type"_s, u"checkmark"_s}, {u"toggle-state"_s, 1}}),
        node(10, {{u"type"_s, u"separator"_s}}),
        node(11, {{u"label"_s, u"Hidden"_s}, {u"visible"_s, false}}),
        node(12, {{u"label"_s, u"Q_uit"_s}, {u"icon-name"_s, u"application-exit"_s}}),
    });
    SourceMenu m = dbusMenuSource(root, u":1.7"_s, u"/MenuBar"_s);
    CHECK(m.items.size() == 5 && m.items[0].label == "Open" && m.items[0].ref == "7");
    CHECK(m.items[1].toggle == Toggle::Check && m.items[1].checked);
    CHECK(m.items[2].kind == SourceItem::Kind::Separator);
    CHECK(!m.items[3].visible);
    m.title = "Test tray";
    const Slice pie = translate(m, {});
    CHECK((ids(pie) == std::vector<std::string>{"action:open", "action:mute", "action:quit", "action:hidden"}));
    CHECK(pie.items[2].control == "pull" && pie.items[2].actionArgs.at("ref") == "12" && pie.items[2].actionArgs.at("service") == ":1.7");
    CHECK(pie.items[1].control == "flip" && pie.items[1].checked);
    CHECK(!pie.items[3].enabled);
    CHECK(engineAccepts(toMenuDocument(pie)));
}

/// What the host adds for telling the app's Quit: the words in the person's
/// language, the names of the program behind the menu, and submenus.
void quitByItsWords()
{
    const DBusMenuNode root = node(0, {}, {
        node(1, {{u"label"_s, u"E_xit Sample"_s}}),
        node(2, {{u"label"_s, u"Quit"_s}, {u"children-display"_s, u"submenu"_s}}),
        node(3, {{u"label"_s, u"_Quit"_s}}),
    });
    // This process owns the service, where there is a session bus.
    const QDBusConnection bus = QDBusConnection::sessionBus();
    const SourceMenu m = dbusMenuSource(root, bus.isConnected() ? bus.baseService() : u":1.7"_s, u"/MenuBar"_s);
    CHECK(m.quitWords == quitWords());
    CHECK(m.items[0].label == "Exit Sample" && m.items[1].submenu && !m.items[2].submenu && m.items[2].label == "Quit");
    if (bus.isConnected()) {
        const std::string program = QFileInfo(QCoreApplication::applicationFilePath()).fileName().toStdString();
        CHECK(!m.appNames.empty() && m.appNames.front() == program);
    } else {
        std::printf("no session bus: the program's name is not checked\n");
    }
    // Not looked up when no wording needs it.
    CHECK(dbusMenuSource(node(0, {}, {node(3, {{u"label"_s, u"_Quit"_s}})}), bus.baseService(), u"/MenuBar"_s).appNames.empty());

    // Qt's own translation, where it is installed.
    if (QFileInfo::exists(QLibraryInfo::path(QLibraryInfo::TranslationsPath) + u"/qtbase_de.qm"_s)) {
        CHECK((qtQuitWords(QLocale(u"de_DE"_s)) == std::vector<std::string>{"%1 beenden", "Beenden"}));
    } else {
        std::printf("no qtbase translations: their words are not checked\n");
    }
    // KDE's Delete, Clear and Reset, for a tray menu's entries that erase.
    CHECK(m.eraseWords.remove == eraseWords().remove && m.eraseWords.reset == eraseWords().reset);
    if (!QStandardPaths::locate(QStandardPaths::GenericDataLocation, u"locale/de/LC_MESSAGES/kwidgetsaddons6_qt.qm"_s).isEmpty()) {
        const EraseWords de = kdeEraseWords(QLocale(u"de_DE"_s));
        CHECK(de.remove == std::vector<std::string>{"Löschen"} && de.erase == std::vector<std::string>{"Alles löschen"}
              && de.reset == std::vector<std::string>{"Zurücksetzen"});
    } else {
        std::printf("no KDE translations: their words are not checked\n");
    }
}

void qmenu()
{
    QMenu menu;
    QAction *open = menu.addAction(u"&Open"_s);
    open->setObjectName(u"file_open"_s);
    menu.setDefaultAction(open);
    menu.addAction(u"Ping"_s); // no object name: the label is the key, as in the Table
    QAction *copy = menu.addAction(QIcon::fromTheme(u"edit-copy"_s), u"Copy"_s);
    copy->setObjectName(u"edit_copy"_s);
    menu.addSection(u"Zoom"_s);
    auto *group = new QActionGroup(&menu);
    for (const QString &z : {u"50%"_s, u"100%"_s, u"200%"_s}) {
        QAction *a = menu.addAction(z);
        a->setCheckable(true);
        a->setChecked(z == u"100%"_s);
        group->addAction(a);
    }
    QMenu *late = menu.addMenu(u"Recent"_s);
    QObject::connect(late, &QMenu::aboutToShow, late, [late] {
        if (late->isEmpty()) {
            late->addAction(u"notes.md"_s);
        }
    });

    const SourceMenu m = qmenuSource(&menu);
    CHECK(m.actionType == "qmenu.trigger");
    CHECK(m.items[0].name == "file_open" && m.items[0].label == "Open" && m.items[0].role == Role::Default);
    CHECK(m.items[3].kind == SourceItem::Kind::Section && m.items[3].label == "Zoom");
    CHECK(m.items[4].toggle == Toggle::Radio);
    CHECK(m.items.back().children.size() == 1); // filled in on aboutToShow

    const Slice pie = translate(m, {});
    // Five slices at 0, 72, 144, 216, 288: Open at the top, Copy nearest 9 o'clock (288).
    CHECK((ids(pie) == std::vector<std::string>{"action:file-open", "action:ping", "choice:zoom", "action:recent", "action:edit-copy"}));
    const Slice &zoom = pie.items[2];
    CHECK(zoom.label == "Zoom" && zoom.description == "100%" && zoom.items.size() == 3 && zoom.items[1].checked);
    CHECK(engineAccepts(toMenuDocument(pie)));

    // A ref finds the action again, also inside a submenu.
    CHECK(qmenuAction(&menu, QString::fromStdString(pie.items[1].actionArgs.at("ref")))->text() == u"Ping"_s);
    CHECK(qmenuAction(&menu, QString::fromStdString(pie.items[3].items[0].actionArgs.at("ref")))->text() == u"notes.md"_s);
    CHECK(!qmenuAction(&menu, u"99"_s) && !qmenuAction(&menu, u"x"_s));
}
void sharedSlotMemory()
{
    // Several writers (the host, The Timepiece) update the same file: under
    // updateSlotMemory's lock, none of their updates is lost.
    QTemporaryDir dir;
    const QString path = dir.filePath(u"tick-tock/context-pie-slots"_s);
    std::vector<std::thread> writers;
    for (int t = 0; t < 4; ++t) {
        writers.emplace_back([t, path] {
            for (int i = 0; i < 25; ++i) {
                updateSlotMemory(path, [&](SlotMemory &m) {
                    auto level = m.level("app|tray|");
                    level.push_back({"action:" + std::to_string(t) + "-" + std::to_string(i), "x", "", 0, 1});
                    m.setLevel("app|tray|", level);
                }, 10000);
            }
        });
    }
    for (auto &w : writers) {
        w.join();
    }
    bool read = false;
    updateSlotMemory(path, [&](SlotMemory &m) {
        read = true;
        CHECK(m.level("app|tray|").size() == 100);
    });
    CHECK(read);
    CHECK(!QFile::exists(path + u".lock"_s));
}

/// A made-up desktop file in the test's applications folder.
QString writeDesktopFile(const QString &id, const QByteArray &body)
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + u"/applications"_s;
    QDir().mkpath(dir);
    QFile f(dir + u'/' + id + u".desktop"_s);
    CHECK(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
    f.write(body);
    return f.fileName();
}

// Round 32, item 36: an entry that starts an app shows that app's icon and
// names it (appId). Stand-ins shaped like the cases seen: a printer app that
// borrows "printer" and an entry with no icon of its own; a messaging app
// that shares its icon name with its parent app; a service menu, which is no
// app; an app's own action with an icon of its own, which keeps it.
void appEntries()
{
    const QString printersFile = writeDesktopFile(u"org.example.Printers"_s, "[Desktop Entry]\nType=Application\nName=Printers\nIcon=printer\nExec=true\n");
    writeDesktopFile(u"org.example.Connect"_s, "[Desktop Entry]\nType=Application\nName=Connect\nIcon=org.example.connect\nExec=true\n");
    const QString smsFile = writeDesktopFile(u"org.example.Connect.sms"_s, "[Desktop Entry]\nType=Application\nName=Connect SMS\nIcon=org.example.connect\nExec=true\n");
    const QString serviceMenu = QDir::temp().filePath(u"tt-readers-servicemenu.desktop"_s);
    {
        QFile f(serviceMenu);
        CHECK(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
        f.write("[Desktop Entry]\nType=Service\nX-KDE-ServiceTypes=KonqPopupMenu/Plugin\nActions=hello\n\n[Desktop Action hello]\nName=Hello\nIcon=printer\nExec=true\n");
    }
    const KService::Ptr printers(new KService(printersFile));
    const KService::Ptr sms(new KService(smsFile));
    CHECK(printers->isValid() && printers->isApplication());

    QMenu menu;
    // A launcher whose action names the app by its desktop file (no icon of its own).
    menu.addAction(u"Configure Printers…"_s)->setData(u"org.example.Printers.desktop"_s);
    // KIO's "Open with": the app's KService, its icon a name another thing uses.
    QAction *openWith = menu.addAction(QIcon::fromTheme(u"printer"_s), u"Open with Printers"_s);
    openWith->setObjectName(u"openwith"_s);
    openWith->setData(QVariant::fromValue(printers));
    // Two apps with one icon name: the id tells which.
    menu.addAction(u"Send SMS"_s)->setData(QVariant::fromValue(sms));
    // A desktop file by path, as a URL.
    menu.addAction(u"Printers by path"_s)->setData(QUrl::fromLocalFile(printersFile));
    // A service menu's action: no app.
    menu.addAction(u"Hello"_s)->setData(QVariant::fromValue(KService::Ptr(new KService(serviceMenu))));
    // An app's own desktop actions: with an icon of its own it keeps it; without, the app's.
    menu.addAction(u"New queue"_s)->setData(QVariant::fromValue(KServiceAction(u"new"_s, u"New queue"_s, u"list-add"_s, u"true"_s, false, printers)));
    menu.addAction(u"Queue"_s)->setData(QVariant::fromValue(KServiceAction(u"queue"_s, u"Queue"_s, QString(), u"true"_s, false, printers)));
    // Data that names nothing.
    menu.addAction(u"Plain"_s)->setData(u"not-a-desktop-file"_s);
    menu.addAction(u"Gone"_s)->setData(u"org.example.NotInstalled.desktop"_s);

    const SourceMenu m = qmenuSource(&menu);
    CHECK(m.items.size() == 9);
    CHECK(m.items[0].app == "org.example.Printers" && m.items[0].icon == "printer");
    CHECK(m.items[1].app == "org.example.Printers" && m.items[1].icon == "printer");
    CHECK(m.items[2].app == "org.example.Connect.sms" && m.items[2].icon == "org.example.connect");
    CHECK(m.items[3].app == "org.example.Printers");
    CHECK(m.items[4].app.empty() && m.items[4].icon.empty());
    CHECK(m.items[5].app.empty());
    CHECK(m.items[6].app == "org.example.Printers" && m.items[6].icon == "printer");
    CHECK(m.items[7].app.empty() && m.items[8].app.empty());

    // In the pie: appId on those slices, and nowhere else.
    const Slice pie = translate(m, {});
    std::map<std::string, std::string> appIds;
    for (const auto &sl : pie.items) {
        appIds[sl.label] = sl.appId;
    }
    CHECK(appIds["Configure Printers…"] == "org.example.Printers" && appIds["Send SMS"] == "org.example.Connect.sms");
    CHECK(appIds["Hello"].empty() && appIds["New queue"].empty() && appIds["Plain"].empty());
    const std::string doc = toMenuDocument(pie);
    CHECK(doc.find("\"appId\":\"org.example.Connect.sms\"") != std::string::npos);
    CHECK(engineAccepts(doc));

    // The same over DBusMenu, as the Qt bridge sends it (x-ticktock-app).
    const DBusMenuNode root = node(0, {}, {
        node(3, {{u"label"_s, u"Configure Printers…"_s}, {u"x-ticktock-app"_s, u"org.example.Printers"_s}}),
        node(4, {{u"label"_s, u"Send SMS"_s}, {u"icon-name"_s, u"mail-message"_s}, {u"x-ticktock-app"_s, u"org.example.Connect.sms.desktop"_s}}),
        node(5, {{u"label"_s, u"Settings"_s}, {u"icon-name"_s, u"configure"_s}}),
    });
    const SourceMenu d = dbusMenuSource(root, u":1.9"_s, u"/Menu"_s);
    CHECK(d.items[0].app == "org.example.Printers" && d.items[0].icon == "printer");
    CHECK(d.items[1].app == "org.example.Connect.sms" && d.items[1].icon == "org.example.connect");
    CHECK(d.items[2].app.empty() && d.items[2].icon == "configure");
    QFile::remove(serviceMenu);
}
} // namespace

// Qt's own text menus write the shortcut into the text after a tab: the
// label stops there and the rest is the shortcut.
void tabShortcut()
{
    QMenu menu;
    menu.addAction(u"&Paste\tCtrl+V"_s)->setObjectName(u"edit-paste"_s);
    QAction *own = menu.addAction(u"Copy\tCtrl+C"_s);
    own->setShortcut(QKeySequence(u"Ctrl+Insert"_s));
    const SourceMenu m = qmenuSource(&menu);
    CHECK(m.items[0].label == "Paste" && m.items[0].shortcut == "Ctrl+V");
    CHECK(m.items[1].label == "Copy" && m.items[1].shortcut == "Ctrl+Ins"); // its own shortcut wins
}

// No file to name: an empty list, or only empty or invalid URLs, gives no
// targets, and FileActions on them is empty instead of crashing inside
// KFileItemActions (audit F-01).
void noFiles()
{
    CHECK(fileTargetUrls({}).isEmpty());
    CHECK(fileTargetUrls({QString(), u"  "_s}).isEmpty());
    QTemporaryDir dir;
    const QString file = dir.filePath(u"a.txt"_s);
    QFile f(file);
    CHECK(f.open(QIODevice::WriteOnly));
    f.close();
    const QList<QUrl> one = fileTargetUrls({QString(), file});
    CHECK(one.size() == 1 && one.first() == QUrl::fromLocalFile(file));
    const FileActions none({});
    CHECK(none.menu()->actions().isEmpty());
    CHECK(none.urls().isEmpty());
    const FileActions invalid({QUrl()});
    CHECK(invalid.menu()->actions().isEmpty());
    CHECK(invalid.urls().isEmpty());
    const FileActions real({QUrl::fromLocalFile(file)});
    CHECK(real.urls().size() == 1);
    CHECK(real.title() == u"a.txt"_s);
}

int main(int argc, char **argv)
{
    QStandardPaths::setTestModeEnabled(true); // the made-up apps go to a test folder
    QApplication app(argc, argv);
    dbusMenu();
    quitByItsWords();
    appEntries();
    qmenu();
    tabShortcut();
    sharedSlotMemory();
    noFiles();
    if (failures) {
        std::fprintf(stderr, "%d check(s) failed\n", failures);
        return 1;
    }
    std::printf("readers: all checks passed\n");
    return 0;
}

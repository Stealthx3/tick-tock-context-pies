// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The readers (host layer) without D-Bus: a DBusMenu layout and a QMenu read
// into source menus and translated, with ids from labels and object names,
// refs that find the item again, radio groups, late submenus and the default
// action.

#include "check.h"

#include <menureaders.h>

#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QFile>
#include <QMenu>
#include <QTemporaryDir>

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
    QApplication app(argc, argv);
    dbusMenu();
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

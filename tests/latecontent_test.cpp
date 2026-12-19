// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

// What an app puts into its menu late, as changes to the open pie.

#include "latecontent.h"
#include "menuwatch.h"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QJsonArray>
#include <QJsonDocument>

#include <algorithm>
#include <cstdio>
#include <string>

using namespace ticktock::contextpies;

namespace
{
int failures = 0;
void check(bool ok, const char *what)
{
    if (!ok) {
        std::printf("FAIL %s\n", what);
        ++failures;
    }
}
QJsonObject json(const char *text)
{
    return QJsonDocument::fromJson(QByteArray(text).replace('\'', '"')).object();
}

SourceItem item(const char *ref, const char *label, const char *icon = "")
{
    SourceItem i;
    i.ref = ref;
    i.label = label;
    i.icon = icon;
    return i;
}
QJsonObject pieOf(const SourceMenu &menu)
{
    TranslateOptions o;
    o.app = "sample";
    o.targetKind = "tray";
    return QJsonDocument::fromJson(QByteArray::fromStdString(toMenuDocument(translate(menu, o)))).object().value(QStringLiteral("menu")).toObject();
}
QJsonObject slice(const QJsonObject &pie, const char *id)
{
    for (const QJsonValue &v : pie.value(QStringLiteral("items")).toArray()) {
        if (v[QStringLiteral("id")].toString() == QLatin1String(id)) {
            return v.toObject();
        }
    }
    return {};
}
QString says(const QJsonObject &pie, const char *id)
{
    return slice(pie, id).value(QStringLiteral("label")).toString();
}
bool pulled(const QJsonObject &pie, const char *id)
{
    return slice(pie, id).value(QStringLiteral("control")).toObject().value(QStringLiteral("type")).toString() == QStringLiteral("pull");
}

/// A tray app's menu, whose only names are its labels, while its pie is open.
void renamed()
{
    SourceMenu opened;
    opened.title = "Sample";
    opened.actionType = "dbusmenu.event";
    opened.items = {item("1", "Open"), item("2", "Pause", "media-playback-pause"), item("3", "Purge", "edit-delete"), item("4", "Clear history"),
                    item("5", "Quit Sample")};
    SourceItem devices = item("6", "Devices (1)");
    devices.submenu = true;
    devices.children = {item("7", "Desk lamp, 80 %"), item("8", "Clear all")};
    opened.items.push_back(devices);
    const QJsonObject pie = pieOf(opened);
    check(pulled(pie, "action:purge") && pulled(pie, "action:clear-history") && pulled(pie, "action:quit-sample"), "three are pulled");

    SourceMenu now = opened;
    now.title.clear();
    now.items[1] = item("2", "Resume", "media-playback-start");
    now.items[2] = item("3", "Purging 3 of 9");
    now.items[3].label = "History, 12 entries";
    now.items[4].label = "Finishing 2 uploads";
    now.items[5].label = "Devices (2)";
    now.items[5].children[0].label = "Desk lamp, 40 %";
    now.items[5].children[1].label = "Nothing to do";
    QJsonObject open = pie;
    auto changes = lateChanges(open, pieOf(asOpened(now, opened, true)));
    check(says(open, "action:pause") == QStringLiteral("Resume"), "a new label in the slice it had");
    check(slice(open, "action:pause").value(QStringLiteral("icon")) != slice(pie, "action:pause").value(QStringLiteral("icon")), "and a new icon");
    check(says(open, "action:quit-sample") == QStringLiteral("Finishing 2 uploads") && pulled(open, "action:quit-sample"), "a renamed Quit is pulled still");
    check(says(open, "action:clear-history") == QStringLiteral("History, 12 entries") && pulled(open, "action:clear-history"), "and what erases");
    check(says(open, "action:purge") == QStringLiteral("Purging 3 of 9") && pulled(open, "action:purge"), "and what its icon told");
    check(!slice(open, "action:open").isEmpty() && !pulled(open, "action:open") && !pulled(open, "action:pause"), "the others are not");
    const QJsonObject in = slice(open, "action:devices-1");
    check(in.value(QStringLiteral("label")).toString() == QStringLiteral("Devices (2)"), "a submenu's label");
    check(says(in, "action:desk-lamp-80") == QStringLiteral("Desk lamp, 40 %") && pulled(in, "action:clear-all"), "and what is in it, by the same rules");
    check(std::none_of(changes.begin(), changes.end(),
                       [](const LateChange &c) {
                           return c.item.contains(QStringLiteral("enabled"));
                       }),
          "nothing is dimmed");
    check(slice(open, "action:pause").value(QStringLiteral("action")).toObject() == slice(pie, "action:pause").value(QStringLiteral("action")).toObject(),
          "it runs what it ran");
    // And back again.
    changes = lateChanges(open, pieOf(asOpened(opened, opened, true)));
    check(open == pie, "back as it was");

    // Two of one name, one of them renamed.
    SourceMenu twins;
    twins.items = {item("1", "Screen"), item("2", "Screen"), item("3", "Open")};
    QJsonObject two = pieOf(twins);
    SourceMenu one = twins;
    one.items[1].label = "Projector";
    lateChanges(two, pieOf(asOpened(one, twins, true)));
    check(says(two, "action:screen") == QStringLiteral("Screen") && says(two, "action:screen-2") == QStringLiteral("Projector"), "the second of one name");
}

/// The menu built anew: other DBusMenu ids, counted from one again.
void builtAnew()
{
    SourceMenu opened;
    opened.actionType = "dbusmenu.event";
    opened.items = {item("1", "Open"), item("2", "Mute"), item("3", "Quit")};
    opened.items[1].toggle = Toggle::Check;
    const QJsonObject pie = pieOf(opened);

    SourceMenu now = opened;
    now.items = {item("1", "What is new"), item("2", "Open"), item("3", "Settings"), item("4", "Quit")};
    QJsonObject open = pie;
    lateChanges(open, pieOf(asOpened(now, opened, true)));
    check(open.value(QStringLiteral("items")).toArray().size() == 3, "a new entry waits");
    check(says(open, "action:open") == QStringLiteral("Open") && says(open, "action:quit") == QStringLiteral("Quit"), "known by their labels");
    check(slice(open, "action:open")[QStringLiteral("action")][QStringLiteral("args")][QStringLiteral("ref")].toString() == QStringLiteral("2"),
          "with the ids they have now");
    check(!slice(open, "action:mute").value(QStringLiteral("enabled")).toBool(true) && says(open, "action:mute") == QStringLiteral("Mute"), "Mute is gone");
    // An id that is something of another kind now is not a rename.
    now.items = {item("1", "Open"), item("2", "Settings"), item("3", "Quit")};
    open = pie;
    lateChanges(open, pieOf(asOpened(now, opened, true)));
    check(says(open, "action:mute") == QStringLiteral("Mute") && !slice(open, "action:mute").value(QStringLiteral("enabled")).toBool(true), "a switch is no Settings");
}

/// Eight entries and a ninth: a menu of nine has a More, the open pie has not.
void ninth()
{
    SourceMenu opened;
    for (const char *n : {"1", "2", "3", "4", "5", "6", "7", "8"}) {
        opened.items.push_back(item(n, (std::string("Entry ") + n).c_str()));
    }
    const QJsonObject pie = pieOf(opened);
    check(pie.value(QStringLiteral("items")).toArray().size() == 8, "eight on the ring");
    SourceMenu now = opened;
    now.items.push_back(item("9", "Entry 9"));
    QJsonObject open = pie;
    check(lateChanges(open, pieOf(asOpened(now, opened, true))).isEmpty(), "a ninth pushes none off");
    check(asOpened(now, opened, false).items.size() == 9, "in a pie with More it is in More");
}

/// A whole document, as a host keeps it: changed by the app, flipped by the person.
void followed()
{
    const auto documentOf = [](const SourceMenu &menu) {
        TranslateOptions o;
        o.app = "sample";
        o.targetKind = "tray";
        return QString::fromStdString(toMenuDocument(translate(menu, o)));
    };
    const auto root = [](const QString &document) {
        return QJsonDocument::fromJson(document.toUtf8()).object().value(QStringLiteral("menu")).toObject();
    };
    // Nine entries, most of them actions: a switch is on the pie and in More.
    SourceMenu opened;
    opened.actionType = "dbusmenu.event";
    opened.items.push_back(item("1", "Mute"));
    opened.items[0].toggle = Toggle::Check;
    for (const char *n : {"2", "3", "4", "5", "6", "7", "8", "9"}) {
        opened.items.push_back(item(n, (std::string("Entry ") + n + "…").c_str()));
    }
    const QString start = documentOf(opened);
    QString document = start;
    const auto args = slice(root(document), "action:mute").value(QStringLiteral("action")).toObject().value(QStringLiteral("args")).toObject().toVariantMap();
    const QList<QStringList> both{{QStringLiteral("action:mute")}, {QLatin1String(moreId), QStringLiteral("action:mute")}};
    const auto same = [&both](const QList<QStringList> &paths) {
        return paths.size() == 2 && paths.contains(both[0]) && paths.contains(both[1]);
    };
    check(same(switchesOf(document, args)), "a switch is on the pie and in More");
    check(same(setSwitches(document, args, true)), "flipped in both");
    SourceMenu now = opened;
    now.items[0].checked = true;
    check(followMenu(document, now, opened, documentOf).isEmpty(), "the app agrees: nothing to show");
    check(followMenu(document, SourceMenu{}, opened, documentOf).isEmpty() && switchesOf(document, args).size() == 2, "an empty menu changes nothing");

    // The app turns it off again: both places, and More as a whole behind them.
    const auto changes = followMenu(document, opened, opened, documentOf);
    QList<QStringList> paths;
    for (const LateChange &c : changes) {
        paths << c.path;
        check(!c.item.value(QStringLiteral("checked")).toBool(), "off");
    }
    check(same(paths), "both places follow");
    check(root(document) == root(start), "as it opened");
    const auto submenus = around(document, paths);
    check(submenus.size() == 1 && submenus[0].path == QStringList{QLatin1String(moreId)} && submenus[0].item == slice(root(document), moreId),
          "More, whole, once");
}

/// Waits, with events, for `ms`.
void spin(int ms)
{
    QEventLoop loop;
    QTimer::singleShot(ms, Qt::PreciseTimer, &loop, &QEventLoop::quit);
    loop.exec();
}

void pace()
{
    int reads = 0;
    ReadPace p([&reads] {
        ++reads;
    });
    p.changed();
    spin(100);
    check(reads == 0, "not read before the pie is open");
    p.start();
    p.changed();
    p.changed();
    spin(150);
    check(reads == 1, "several changes at once are one");
    p.changed();
    spin(500);
    check(reads == 1, "one reading at a time");
    p.done();
    spin(150);
    check(reads == 2, "the change meanwhile is read after it");
    p.done();
    spin(500);
    check(reads == 2, "nothing changed, nothing read");

    // A change every 5 ms for two seconds.
    reads = 0;
    ReadPace *fast = nullptr;
    ReadPace f([&] {
        ++reads;
        fast->done();
    });
    fast = &f;
    f.start();
    QTimer often;
    often.setTimerType(Qt::PreciseTimer);
    QObject::connect(&often, &QTimer::timeout, &f, &ReadPace::changed);
    often.start(5);
    QElapsedTimer t;
    t.start();
    spin(2000);
    const qint64 most = t.elapsed() * 10 / (ReadPace::interval * 9) + 1; // a coarse timer may be early
    often.stop();
    check(reads >= 3 && reads <= most, "a few readings a second");
    std::printf("read %d times in 2 s (at most %lld)\n", reads, most);
}
} // namespace

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    const QJsonObject loading = json("{'id':'file','items':[{'id':'open','label':'Open'},{'id':'mark','label':'Mark','items':["
                                     "{'id':'fav','label':'Favorite'},{'id':'act','label':'Activities','items':[{'id':'l','label':'Loading'}]}]}]}");
    const QJsonObject there = json("{'id':'file','items':[{'id':'open','label':'Open'},{'id':'mark','label':'Mark','items':["
                                   "{'id':'fav','label':'Favorite'},{'id':'act','label':'Activities','items':[{'id':'a','label':'Home'},{'id':'b','label':'Work'}]}]}]}");

    QJsonObject menu = loading;
    auto changes = lateChanges(menu, there);
    check(changes.size() == 1 && changes[0].path == QStringList{QStringLiteral("mark"), QStringLiteral("act")}, "only the submenu that filled");
    check(changes.size() == 1 && changes[0].item.value(QStringLiteral("items")).toArray().size() == 2, "with what is in it now");
    check(menu == there, "the document follows");
    check(lateChanges(menu, there).isEmpty(), "nothing more to say");

    // One entry of the same submenu: that one alone, so an open submenu stays.
    QJsonObject checked = json("{'id':'m','items':[{'id':'s','items':[{'id':'a','checked':false},{'id':'b'}]}]}");
    changes = lateChanges(checked, json("{'id':'m','items':[{'id':'s','items':[{'id':'a','checked':true},{'id':'b'}]}]}"));
    check(changes.size() == 1 && changes[0].path.size() == 2 && changes[0].path.last() == QStringLiteral("a"), "one entry inside");

    // Gone from the root: dimmed, once; new on the root: next time.
    QJsonObject gone = json("{'id':'m','items':[{'id':'a','label':'A'},{'id':'b','label':'B'}]}");
    const QJsonObject after = json("{'id':'m','items':[{'id':'c','label':'C'},{'id':'b','label':'B'}]}");
    changes = lateChanges(gone, after);
    check(changes.size() == 1 && changes[0].path == QStringList{QStringLiteral("a")} && !changes[0].item.value(QStringLiteral("enabled")).toBool(true),
          "gone is dimmed in its place");
    check(gone.value(QStringLiteral("items")).toArray().size() == 2, "no slice comes or goes");
    check(lateChanges(gone, after).isEmpty(), "dimmed once");

    // A radio group's slice says its current choice: its options change where
    // they are, so they do while it is open, and then the slice itself.
    QJsonObject radio = json("{'id':'m','items':[{'id':'r','label':'A','items':[{'id':'a','checked':true},{'id':'b','checked':false}]}]}");
    const QJsonObject chosen = json("{'id':'m','items':[{'id':'r','label':'B','items':[{'id':'a','checked':false},{'id':'b','checked':true}]}]}");
    changes = lateChanges(radio, chosen);
    check(changes.size() == 3 && changes[0].path.size() == 2 && changes[1].path.size() == 2 && changes[2].path == QStringList{QStringLiteral("r")},
          "the options, then their group");
    check(radio == chosen, "the group follows");

    renamed();
    builtAnew();
    ninth();
    followed();
    pace();

    // Another pie altogether.
    QJsonObject other = json("{'id':'m','items':[{'id':'a'}]}");
    check(lateChanges(other, json("{'id':'file','items':[{'id':'a','label':'x'}]}")).isEmpty(), "another kind of pie changes nothing");
    check(lateChanges(other, json("{'id':'m','items':[{'id':'z'}]}")).isEmpty(), "nor one that shares no entry");

    if (failures == 0) {
        std::printf("ok\n");
    }
    return failures ? 1 : 0;
}

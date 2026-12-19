// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

// What an app puts into its menu late, as changes to the open pie.

#include "latecontent.h"

#include <QJsonArray>
#include <QJsonDocument>

#include <cstdio>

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
} // namespace

int main()
{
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

    // Another pie altogether.
    QJsonObject other = json("{'id':'m','items':[{'id':'a'}]}");
    check(lateChanges(other, json("{'id':'file','items':[{'id':'a','label':'x'}]}")).isEmpty(), "another kind of pie changes nothing");
    check(lateChanges(other, json("{'id':'m','items':[{'id':'z'}]}")).isEmpty(), "nor one that shares no entry");

    if (failures == 0) {
        std::printf("ok\n");
    }
    return failures ? 1 : 0;
}

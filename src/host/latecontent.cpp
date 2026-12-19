// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "latecontent.h"

#include <QHash>
#include <QJsonArray>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace ticktock::contextpies
{

namespace
{
QString idOf(const QJsonValue &item)
{
    return item[u"id"_s].toString();
}
QStringList idsOf(const QJsonObject &menu)
{
    QStringList ids;
    const QJsonArray items = menu.value(u"items"_s).toArray();
    for (const QJsonValue &v : items) {
        ids << idOf(v);
    }
    return ids;
}

void compare(QJsonObject &menu, const QJsonObject &now, const QStringList &path, QList<LateChange> &out)
{
    QHash<QString, QJsonObject> found;
    const QJsonArray nowItems = now.value(u"items"_s).toArray();
    for (const QJsonValue &v : nowItems) {
        found.insert(idOf(v), v.toObject());
    }
    QJsonArray items = menu.value(u"items"_s).toArray();
    for (qsizetype i = 0; i < items.size(); ++i) {
        QJsonObject item = items.at(i).toObject();
        const QString id = idOf(item);
        if (id.isEmpty()) {
            continue;
        }
        const QStringList at = path + QStringList{id};
        const auto it = found.constFind(id);
        if (it == found.constEnd()) {
            if (item.value(u"enabled"_s).toBool(true)) {
                item[u"enabled"_s] = false;
                out << LateChange{at, item};
            }
        } else if (item != *it) {
            if (!idsOf(item).isEmpty() && idsOf(item) == idsOf(*it)) {
                compare(item, *it, at, out);
            }
            if (item != *it) {
                item = *it;
                out << LateChange{at, item};
            }
        }
        items[i] = item;
    }
    menu[u"items"_s] = items;
}

/// What tells an item from the others in its menu, over time: its name, else
/// its label.
const std::string &nameOf(const SourceItem &item)
{
    return item.name.empty() ? item.label : item.name;
}

/// The item of `opened` that `item`, one of `now`, was when the pie opened.
const SourceItem *was(const SourceItem &item, const std::vector<SourceItem> &now, const std::vector<SourceItem> &opened)
{
    const auto same = std::find_if(opened.begin(), opened.end(), [&item](const SourceItem &i) {
        return i.kind == SourceItem::Kind::Action && nameOf(i) == nameOf(item);
    });
    if (same != opened.end()) {
        return &*same;
    }
    if (!item.name.empty() || item.ref.empty()) {
        return nullptr;
    }
    const auto it = std::find_if(opened.begin(), opened.end(), [&item](const SourceItem &i) {
        return i.kind == SourceItem::Kind::Action && i.name.empty() && i.ref == item.ref;
    });
    if (it == opened.end() || it->toggle != item.toggle || it->submenu != item.submenu) {
        return nullptr;
    }
    // Its DBusMenu id alone is not enough: a menu built anew may count from
    // one again. Then the one that had this id is still there, with another.
    const bool moved = std::any_of(now.begin(), now.end(), [&](const SourceItem &i) {
        return i.kind == SourceItem::Kind::Action && nameOf(i) == it->label && std::none_of(opened.begin(), opened.end(), [&i](const SourceItem &o) {
                   return o.ref == i.ref && nameOf(o) == nameOf(i);
               });
    });
    return moved ? nullptr : &*it;
}

void asOpened(std::vector<SourceItem> &now, const std::vector<SourceItem> &opened, bool newWait)
{
    std::vector<SourceItem> kept;
    for (const SourceItem &i : now) {
        SourceItem item = i;
        const SourceItem *before = item.kind == SourceItem::Kind::Action ? was(item, now, opened) : nullptr;
        if (before) {
            if (before->label != item.label || before->icon != item.icon) {
                item.before = SourceItem::Before{before->label, before->icon};
            }
            asOpened(item.children, before->children, false);
        } else if (newWait && item.kind == SourceItem::Kind::Action) {
            continue;
        }
        kept.push_back(std::move(item));
    }
    now = std::move(kept);
}
} // namespace

SourceMenu asOpened(SourceMenu now, const SourceMenu &opened, bool newWait)
{
    now.title = opened.title;
    now.description = opened.description;
    if (now.appNames.empty()) {
        now.appNames = opened.appNames;
    }
    asOpened(now.items, opened.items, newWait);
    return now;
}

QList<LateChange> lateChanges(QJsonObject &menu, const QJsonObject &now)
{
    QList<LateChange> out;
    if (idOf(menu) != idOf(now)) {
        return out;
    }
    const QStringList before = idsOf(menu), after = idsOf(now);
    const bool shared = std::any_of(before.begin(), before.end(), [&after](const QString &id) {
        return after.contains(id);
    });
    if (shared) {
        compare(menu, now, {}, out);
    }
    return out;
}

} // namespace ticktock::contextpies

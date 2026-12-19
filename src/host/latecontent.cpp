// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "latecontent.h"

#include <QHash>
#include <QJsonArray>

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
QJsonObject withoutItems(QJsonObject item)
{
    item.remove(u"items"_s);
    return item;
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
            if (withoutItems(item) == withoutItems(*it) && !idsOf(item).isEmpty() && idsOf(item) == idsOf(*it)) {
                compare(item, *it, at, out);
            } else {
                item = *it;
                out << LateChange{at, item};
            }
        }
        items[i] = item;
    }
    menu[u"items"_s] = items;
}
} // namespace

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

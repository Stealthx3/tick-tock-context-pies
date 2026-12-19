// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include <QJsonObject>
#include <QList>
#include <QStringList>

// What an app put into its menu after the pie opened (rule 2.23: Dolphin's
// Activities, read while its menu says "Loading…"), as changes to the open
// pie's slices. No slice moves, comes or goes under the pointer: a slice is
// replaced where it is (the pie engine's setItem()).

namespace ticktock::contextpies
{

/// One slice to replace: its path (ids from the root down) and the new item.
struct LateChange {
    QStringList path;
    QJsonObject item;
    bool operator==(const LateChange &) const = default;
};

/// What turns `menu`, the open pie's root, into what `now` says, as small as
/// it can be: inside a submenu with the same entries only those that changed,
/// else the submenu as a whole. `menu` becomes what the pie then shows.
///
/// On the root, whose slices stay as they are placed, an entry that is gone is
/// dimmed and one that is new waits for the next opening (a long menu has it
/// in More at once). Nothing when `now` is another kind of pie, or shares no
/// entry with `menu`.
QList<LateChange> lateChanges(QJsonObject &menu, const QJsonObject &now);

} // namespace ticktock::contextpies

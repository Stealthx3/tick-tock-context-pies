// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include <contextmenu.h>

#include <QJsonObject>
#include <QList>
#include <QStringList>

// What an app put into its menu after the pie opened (rule 2.23: Dolphin's
// Activities, read while its menu says "Loading…"), as changes to the open
// pie's slices. No slice moves, comes or goes under the pointer: a slice is
// replaced where it is (the pie engine's setItem()).

namespace ticktock::contextpies
{

/// `now`, the open pie's menu as the app has it now, ready to be translated
/// into the same places as `opened`, the menu the pie opened with.
///
/// An item the app has renamed (a DBusMenu id `opened` had, with a label it did
/// not have) is the same item: it gets SourceItem::before, so its slice keeps
/// its id, and a Quit that now says something else is still pulled. An app that
/// built its menu anew, with other DBusMenu ids, is followed by the labels.
///
/// `newWait`: first-level items that `opened` did not have are left out. In a
/// pie with no More one would push another off the ring (rule 2.21), and that
/// one's slice would be dimmed.
SourceMenu asOpened(SourceMenu now, const SourceMenu &opened, bool newWait);

/// One slice to replace: its path (ids from the root down) and the new item.
struct LateChange {
    QStringList path;
    QJsonObject item;
    bool operator==(const LateChange &) const = default;
};

/// What turns `menu`, the open pie's root, into what `now` says, as small as
/// it can be: inside a submenu with the same entries only those that changed,
/// else the submenu as a whole. A submenu with the same entries and other words
/// of its own (a radio group's current choice) is both: the entries first, so
/// they show while it is open, then itself. `menu` becomes what the pie then
/// shows.
///
/// On the root, whose slices stay as they are placed, an entry that is gone is
/// dimmed and one that is new waits for the next opening (a long menu has it
/// in More at once). Nothing when `now` is another kind of pie, or shares no
/// entry with `menu`.
QList<LateChange> lateChanges(QJsonObject &menu, const QJsonObject &now);

} // namespace ticktock::contextpies

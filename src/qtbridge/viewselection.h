// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// What is selected in an item view, read from its accessibility interface,
// and which of it a menu is for. Apart from the bridge so that the tests can
// give it a view that answers as Dolphin's does (tests/viewselection_test.cpp).

#pragma once

#include <QPoint>
#include <QRect>
#include <QStringList>

#include <optional>

class QAccessibleInterface;

namespace ticktock::qtbridge
{

/// The names of the selected items, how many there are, and the one the menu
/// is for, in the screen's coordinates as Qt knows them (null: not known).
struct ViewSelection {
    QStringList names;
    int count = 0;
    QRect item;
};

/// Dolphin's item view (KItemListView) hands out wrong items: its list of
/// accessible items grows by one at each item asked for first, which moves
/// every later item it already has one place on (QList::insert() where it
/// means to replace, in KItemListViewAccessible::accessibleDelegate(), seen in
/// 24.12 to 26.08). Asked for Letter.txt, it answers with Budget.csv, for good.
/// Asking for every item once, first to last, before anything else keeps the
/// list in order: each new item then has only empty places after it. So call
/// this before any other question to a view; for other views it does nothing.
void settleView(QAccessibleInterface *view);

/// The selection of `view`, which has a selection interface. The item the menu
/// is for is the selected one under `pointer`, else the current one when it is
/// selected, else the first selected. At most `maxNames` names. An item that
/// does not say itself that it is selected is not believed: it is left out of
/// the names and is never the menu's item.
ViewSelection readSelection(QAccessibleInterface *view, std::optional<QPoint> pointer, int maxNames);

} // namespace ticktock::qtbridge

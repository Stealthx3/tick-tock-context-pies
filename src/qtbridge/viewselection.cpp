// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "viewselection.h"

#include <QAccessible>
#include <QObject>

#include <algorithm>

namespace ticktock::qtbridge
{

namespace
{
/// Larger folders are not gone through item by item: asking a view of 5000
/// items for each of them takes some milliseconds, and the time grows with
/// the square of the number the first time (the list moves at each item).
constexpr int maxVisited = 5000;

bool isDolphinView(QAccessibleInterface *view)
{
    const QObject *o = view ? view->object() : nullptr;
    return o && o->inherits("KItemListView");
}
} // namespace

void settleView(QAccessibleInterface *view)
{
    if (!isDolphinView(view)) {
        return;
    }
    const int count = view->childCount();
    if (count > maxVisited) {
        return;
    }
    for (int i = 0; i < count; ++i) {
        view->child(i);
    }
}

ViewSelection readSelection(QAccessibleInterface *view, std::optional<QPoint> pointer, int maxNames)
{
    ViewSelection out;
    QAccessibleSelectionInterface *selection = view ? view->selectionInterface() : nullptr;
    if (!selection) {
        return out;
    }
    settleView(view);
    out.count = selection->selectedItemCount();
    QAccessibleInterface *first = nullptr;
    QAccessibleInterface *current = nullptr;
    QAccessibleInterface *under = nullptr;
    const auto take = [&](QAccessibleInterface *item) {
        if (!item || !item->isValid() || !item->state().selected) {
            return false;
        }
        first = first ? first : item;
        if (item->state().focused) {
            current = item;
        }
        if (pointer && !under && item->rect().contains(*pointer)) {
            under = item;
        }
        return true;
    };
    // A tree or table (a file dialog's detail view) selects every cell of a
    // row: count rows, and name each by its first cell.
    QAccessibleTableInterface *table = view->tableInterface();
    if (table && table->columnCount() > 1 && table->selectedRowCount() > 0) {
        out.count = table->selectedRowCount();
        const QList<int> rows = table->selectedRows();
        for (const int row : rows) {
            QAccessibleInterface *cell = table->cellAt(row, 0);
            if (cell && out.names.size() < maxNames) {
                out.names << cell->text(QAccessible::Name);
            }
            take(cell);
        }
    } else if (isDolphinView(view) && view->childCount() <= maxVisited) {
        // Dolphin's selectedItem() knows only the last selected item.
        const int children = view->childCount();
        int found = 0;
        for (int i = 0; i < children && found < out.count; ++i) {
            QAccessibleInterface *item = view->child(i);
            if (item && view->indexOfChild(item) == i && take(item)) {
                ++found;
                if (out.names.size() < maxNames) {
                    out.names << item->text(QAccessible::Name);
                }
            }
        }
    } else {
        // Enough to find the one under the pointer among many; names stop sooner.
        const int asked = std::min(out.count, maxVisited);
        for (int i = 0; i < asked; ++i) {
            QAccessibleInterface *item = selection->selectedItem(i);
            if (take(item) && out.names.size() < maxNames) {
                out.names << item->text(QAccessible::Name);
            }
        }
    }
    if (!current) {
        QAccessibleInterface *focus = view->focusChild();
        if (focus && focus != view && focus->isValid() && focus->state().selected) {
            current = focus;
        }
    }
    QAccessibleInterface *item = under ? under : current ? current : first;
    if (item && item->rect().isValid()) {
        out.item = item->rect();
    }
    return out;
}

} // namespace ticktock::qtbridge

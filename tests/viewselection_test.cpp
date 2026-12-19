// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// Which file a menu is for, read from a view's accessibility interface
// (src/qtbridge/viewselection.h), from a view that answers as Dolphin's does:
// its list of accessible items moves on by one at each new item, and
// selectedItem() knows only the last selected one.

#include "viewselection.h"

#include "check.h"

#include <QAccessible>
#include <QAccessibleObject>
#include <QGuiApplication>
#include <QHash>
#include <QSet>

#include <algorithm>

using namespace ticktock::qtbridge;

/// The class name is what the bridge knows Dolphin's view by.
class KItemListView : public QObject
{
    Q_OBJECT
public:
    QStringList files;
    QSet<int> selected;
    int current = 0;
};

namespace
{
QRect place(int index)
{
    return {100 * index, 0, 90, 80};
}

class Item : public QAccessibleInterface
{
public:
    Item(KItemListView *view, int index)
        : m_view(view)
        , m_index(index)
    {
    }
    int index() const { return m_index; }
    bool isValid() const override { return true; }
    QObject *object() const override { return nullptr; }
    QAccessibleInterface *childAt(int, int) const override { return nullptr; }
    QAccessibleInterface *parent() const override { return nullptr; }
    QAccessibleInterface *child(int) const override { return nullptr; }
    int childCount() const override { return 0; }
    int indexOfChild(const QAccessibleInterface *) const override { return -1; }
    QString text(QAccessible::Text) const override { return m_view->files.at(m_index); }
    void setText(QAccessible::Text, const QString &) override { }
    QRect rect() const override { return place(m_index); }
    QAccessible::Role role() const override { return QAccessible::ListItem; }
    QAccessible::State state() const override
    {
        QAccessible::State s;
        s.selected = m_view->selected.contains(m_index);
        s.focused = m_view->current == m_index;
        return s;
    }

private:
    KItemListView *m_view;
    int m_index;
};

/// KItemListViewAccessible, as far as the bridge asks it.
class View : public QAccessibleObject, public QAccessibleSelectionInterface
{
public:
    explicit View(KItemListView *view)
        : QAccessibleObject(view)
        , m_view(view)
    {
    }
    ~View() override { qDeleteAll(m_made); }
    void *interface_cast(QAccessible::InterfaceType t) override
    {
        return t == QAccessible::SelectionInterface ? static_cast<QAccessibleSelectionInterface *>(this) : nullptr;
    }
    QAccessibleInterface *parent() const override { return nullptr; }
    int childCount() const override { return int(m_view->files.size()); }
    QAccessibleInterface *child(int index) const override
    {
        if (index < 0 || index >= childCount()) {
            return nullptr;
        }
        if (m_items.size() <= index) {
            m_items.resize(childCount());
        }
        Item *item = m_items.at(index);
        if (!item) {
            item = new Item(m_view, index);
            m_made.append(item);
            m_items.insert(index, item); // Dolphin's slip: not a replacement
        }
        return item;
    }
    int indexOfChild(const QAccessibleInterface *c) const override { return static_cast<const Item *>(c)->index(); }
    QString text(QAccessible::Text) const override { return {}; }
    QAccessible::Role role() const override { return QAccessible::List; }
    QAccessible::State state() const override { return {}; }

    int selectedItemCount() const override { return int(m_view->selected.size()); }
    QList<QAccessibleInterface *> selectedItems() const override { return {}; }
    QAccessibleInterface *selectedItem(int i) const override
    {
        if (i != 0 || m_view->selected.isEmpty()) {
            return nullptr;
        }
        return child(*std::max_element(m_view->selected.cbegin(), m_view->selected.cend()));
    }
    bool isSelected(QAccessibleInterface *c) const override { return c->state().selected; }
    bool select(QAccessibleInterface *) override { return false; }
    bool unselect(QAccessibleInterface *) override { return false; }
    bool selectAll() override { return false; }
    bool clear() override { return false; }

private:
    KItemListView *m_view;
    mutable QList<Item *> m_items;
    mutable QList<Item *> m_made;
};

QStringList someFiles()
{
    return {QStringLiteral("Letters"), QStringLiteral("Work"), QStringLiteral("Budget.csv"), QStringLiteral("Letter.txt"), QStringLiteral("Meeting notes.txt")};
}

/// Right-clicks on one file after another, in an order that mixes the list
/// up when the view is asked for single items only.
void oneAfterAnother()
{
    KItemListView files;
    files.files = someFiles();
    View view(&files);
    for (const int i : {3, 4, 2, 4, 0, 3, 1, 2, 4}) {
        files.selected = {i};
        files.current = i;
        const ViewSelection read = readSelection(&view, place(i).center(), 20);
        CHECK(read.count == 1);
        CHECK(read.names == QStringList{files.files.at(i)});
        CHECK(read.item == place(i));
        // From the keyboard, with no pointer: the current item.
        CHECK(readSelection(&view, std::nullopt, 20).item == place(i));
    }
    // A file more: its place is after all the others.
    files.files << QStringLiteral("Photo.png");
    files.selected = {5};
    files.current = 5;
    CHECK(readSelection(&view, place(5).center(), 20).names == QStringList{QStringLiteral("Photo.png")});
}

/// Several files: every name, and the ring around the one right-clicked.
void several()
{
    KItemListView files;
    files.files = someFiles();
    files.selected = {2, 3, 4};
    files.current = 4;
    View view(&files);
    for (const int clicked : {2, 3, 4}) {
        const ViewSelection read = readSelection(&view, place(clicked).center(), 20);
        CHECK(read.count == 3);
        CHECK(read.names == files.files.mid(2));
        CHECK(read.item == place(clicked));
    }
    CHECK(readSelection(&view, std::nullopt, 20).item == place(4));
    CHECK(readSelection(&view, place(2).center(), 2).names.size() == 2);
    // The pointer on none of them: the current one.
    CHECK(readSelection(&view, QPoint(-5, -5), 20).item == place(4));
}

/// A list something else already mixed up (a screen reader's questions): a
/// file that cannot be found is not named after another one.
void mixedUpBefore()
{
    KItemListView files;
    files.files = someFiles();
    View view(&files);
    view.child(2);
    view.child(1); // Budget.csv now answers for Letter.txt too
    CHECK(view.child(3)->text(QAccessible::Name) == QStringLiteral("Budget.csv"));
    files.selected = {3};
    files.current = 3;
    const ViewSelection read = readSelection(&view, place(3).center(), 20);
    CHECK(read.count == 1);
    CHECK(read.names.isEmpty() || read.names == QStringList{QStringLiteral("Letter.txt")});
    CHECK(read.item.isNull() || read.item == place(3));
}
} // namespace

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    oneAfterAnother();
    several();
    mixedUpBefore();
    return failures ? 1 : 0;
}

#include "viewselection_test.moc"

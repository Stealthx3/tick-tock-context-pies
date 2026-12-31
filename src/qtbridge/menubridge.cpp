// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "menubridge.h"
#include "contextservice.h"
#include "keyboardback.h"
#include "appofaction.h"
#include "viewselection.h"

#include <QAction>
#include <QActionGroup>
#include <QAccessible>

#include <algorithm>
#include <functional>
#include <memory>
#include <optional>
#include <QApplication>
#include <QCursor>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMetaType>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QContextMenuEvent>
#include <QDropEvent>
#include <QElapsedTimer>
#include <QMouseEvent>
#include <QInputMethodQueryEvent>
#include <QKeyEvent>
#include <QKeySequence>
#include <QLoggingCategory>
#include <QMenu>
#include <QMenuBar>
#include <QQuickItem>
#include <QQuickWindow>
#include <QSet>
#include <QPointer>
#include <QWindow>
#include <QTimer>
#include <QTextEdit>

using namespace Qt::StringLiterals;

QDBusArgument &operator<<(QDBusArgument &arg, const ticktock::qtbridge::LayoutItem &item)
{
    arg.beginStructure();
    arg << item.id << item.properties;
    arg.beginArray(qMetaTypeId<QDBusVariant>());
    for (const auto &child : item.children) {
        arg << QDBusVariant(QVariant::fromValue(child));
    }
    arg.endArray();
    arg.endStructure();
    return arg;
}

const QDBusArgument &operator>>(const QDBusArgument &arg, ticktock::qtbridge::LayoutItem &item)
{
    arg.beginStructure();
    arg >> item.id >> item.properties;
    arg.beginArray();
    while (!arg.atEnd()) {
        QDBusVariant v;
        arg >> v;
        item.children << qdbus_cast<ticktock::qtbridge::LayoutItem>(v.variant().value<QDBusArgument>());
    }
    arg.endArray();
    arg.endStructure();
    return arg;
}

QDBusArgument &operator<<(QDBusArgument &arg, const ticktock::qtbridge::ItemProperties &item)
{
    arg.beginStructure();
    arg << item.id << item.properties;
    arg.endStructure();
    return arg;
}

const QDBusArgument &operator>>(const QDBusArgument &arg, ticktock::qtbridge::ItemProperties &item)
{
    arg.beginStructure();
    arg >> item.id >> item.properties;
    arg.endStructure();
    return arg;
}

Q_DECLARE_LOGGING_CATEGORY(lcBridge)

namespace ticktock::qtbridge
{

namespace
{
const QString hostService = u"org.ticktock.ContextPies"_s;

/// Qt's '&' mnemonic as DBusMenu's '_' ("&&" is a literal '&', '_' doubles).
QString dbusLabel(const QString &text)
{
    QString out;
    for (qsizetype i = 0; i < text.size(); ++i) {
        const QChar c = text.at(i);
        if (c == u'&') {
            if (i + 1 < text.size() && text.at(i + 1) == u'&') {
                out += u'&';
                ++i;
            } else {
                out += u'_';
            }
        } else if (c == u'_') {
            out += u"__"_s;
        } else {
            out += c;
        }
    }
    return out;
}

/// The names of the items selected in the view the menu is for, read from
/// the view's accessibility selection (Qt's item views, Dolphin's view), and
/// how many there are: the focus widget's, else the widget under the
/// pointer's. Nothing when neither is a view with a selection.
struct Selection {
    QStringList names;
    int count = 0;
    QRect item; ///< The selected item the menu is for, in the window's coordinates.
};

/// `pointer`: where the menu was asked for, in global coordinates; none from
/// the keyboard, whose menu is for the current item.
Selection selectionOf(QWidget *widget, std::optional<QPoint> pointer)
{
    QAccessibleInterface *iface = widget ? QAccessible::queryAccessibleInterface(widget) : nullptr;
    for (int depth = 0; iface && depth < 4; ++depth) {
        if (iface->selectionInterface()) {
            const ViewSelection read = readSelection(iface, pointer, MenuExport::maxSelectionNames);
            Selection out{read.names, read.count, {}};
            if (!read.item.isNull()) {
                out.item = QRect(widget->window()->mapFromGlobal(read.item.topLeft()), read.item.size());
            }
            return out;
        }
        QAccessibleInterface *next = iface->focusChild();
        if (!next || next == iface) {
            break;
        }
        iface = next;
    }
    return {};
}

/// The selected text of `widget` (a line edit, a text view), from its
/// accessibility text interface: where it is, in its window's coordinates,
/// from the first selected character to the last, and the text itself (at
/// most 200 characters). Null when nothing is selected.
struct TextSelection {
    QRect rect;
    QString text;
};
TextSelection textSelectionOf(QWidget *widget)
{
    QAccessibleInterface *iface = widget ? QAccessible::queryAccessibleInterface(widget) : nullptr;
    QAccessibleTextInterface *text = iface ? iface->textInterface() : nullptr;
    if (!text || text->selectionCount() < 1) {
        return {};
    }
    int start = 0, end = 0;
    text->selection(0, &start, &end);
    if (end <= start) {
        return {};
    }
    TextSelection out;
    out.text = text->text(start, std::min(end, start + 200)).simplified();
    const QRect r = text->characterRect(start).united(text->characterRect(end - 1)); // global, as Qt knows it
    if (r.isValid()) {
        out.rect = QRect(widget->window()->mapFromGlobal(r.topLeft()), r.size());
    }
    return out;
}

/// The link the menu is for: in a text view (QTextEdit, QTextBrowser), the
/// anchor under the pointer, else the one at its text cursor (a menu from
/// the keyboard). Empty when there is none.
QString linkOf(QWidget *widget)
{
    for (QWidget *w = widget; w; w = w->parentWidget()) {
        if (auto *text = qobject_cast<QTextEdit *>(w)) {
            const QPoint at = text->viewport()->mapFromGlobal(QCursor::pos());
            QString href = text->viewport()->rect().contains(at) ? text->anchorAt(at) : QString();
            if (href.isEmpty()) {
                href = text->textCursor().charFormat().anchorHref();
            }
            return href;
        }
    }
    return {};
}

/// The last drop in this app (a drag and drop of files), until the next
/// press, key or context menu event: a menu that follows it (KIO's Move Here,
/// Copy Here, Link Here) is about where the files were dropped, not about the
/// dragged items still selected where they came from.
struct LastDrop {
    QElapsedTimer when; ///< Invalid: no drop waiting for its menu.
    QRect item; ///< The item dropped on, in its window's coordinates; null over empty space.
};
LastDrop lastDrop;
/// How long after a drop its menu may come (KIO first asks what the target is).
constexpr int dropMenuWithinMs = 10000;
/// The most items of a view looked through for the one dropped on.
constexpr int maxDropScan = 20000;

/// The item of a view at `global` (Qt's global coordinates) in `root`'s
/// window, from the accessibility tree: the deepest view (an interface with
/// a selection, as Dolphin's and Qt's item views have) under the point and
/// its child there, such as the folder the files were dropped on. In the
/// window's coordinates; null over a view's empty space or anything else.
QRect viewItemAt(QObject *root, QWindow *window, const QPoint &global)
{
    QAccessibleInterface *iface = QAccessible::queryAccessibleInterface(root);
    for (int depth = 0; iface && depth < 12; ++depth) {
        settleView(iface);
        QAccessibleInterface *child = iface->childAt(global.x(), global.y());
        if (iface->selectionInterface()) {
            // Dolphin's view reads childAt()'s point in its scene's
            // coordinates, not the screen's: where the child it gives is not
            // under the point, look for the one that is.
            if (!child || child == iface || !child->rect().contains(global)) {
                child = nullptr;
                const int count = std::min(iface->childCount(), maxDropScan);
                for (int i = 0; i < count && !child; ++i) {
                    QAccessibleInterface *c = iface->child(i);
                    if (c && c->rect().isValid() && c->rect().contains(global)) {
                        child = c;
                    }
                }
            }
            if (child) {
                const QRect r = child->rect(); // global, as Qt knows it
                return QRect(window->mapFromGlobal(r.topLeft()), r.size());
            }
            return {};
        }
        if (!child || child == iface) {
            break;
        }
        iface = child;
    }
    return {};
}

/// Notes a drop: on a widget (the drop target the window passed it to) or on
/// a Qt Quick window. The widget's window gets the event first; the widget's
/// own copy comes after it and wins.
void noteDrop(QObject *watched, const QDropEvent *drop)
{
    QWindow *window = nullptr;
    QObject *root = nullptr;
    QPoint global;
    if (auto *w = qobject_cast<QWidget *>(watched)) {
        window = w->window()->windowHandle();
        root = w->window();
        global = w->mapToGlobal(drop->position().toPoint());
    } else if (auto *win = qobject_cast<QWindow *>(watched); win && !win->inherits("QWidgetWindow")) {
        window = win;
        root = win;
        global = win->mapToGlobal(drop->position().toPoint());
    }
    if (!window) {
        return;
    }
    lastDrop.item = viewItemAt(root, window, global);
    lastDrop.when.start();
}

/// The drop a menu opening now follows (once), if any.
std::optional<QRect> takeDrop()
{
    const bool waiting = lastDrop.when.isValid() && !lastDrop.when.hasExpired(dropMenuWithinMs);
    lastDrop.when.invalidate();
    if (!waiting) {
        return std::nullopt;
    }
    return lastDrop.item;
}

/// `askedOf` and `askedAt`: the widget the context menu event went to and its
/// point, in global coordinates. Not always where the pointer is: the home
/// pie's Context slice asks for the menu at a point (contextservice.h). With
/// no such event (an app that opens its menu on a press), the pointer's.
Selection menuSelection(bool fromKeyboard, QWidget *askedOf, QPoint askedAt)
{
    const std::optional<QRect> drop = takeDrop();
    QWidget *focus = QApplication::focusWidget();
    QWidget *under = askedOf ? askedOf : QApplication::widgetAt(QCursor::pos());
    std::optional<QPoint> pointer;
    if (!fromKeyboard && !drop) {
        pointer = askedOf ? askedAt : QCursor::pos();
        // A menu asked for with the pointer is about what is under it: the
        // selection of a view it is not over (a right-click on the location
        // bar, with a file selected) says nothing about it.
        if (focus && under && focus != under && !focus->isAncestorOf(under)) {
            focus = nullptr;
        }
    }
    auto selection = selectionOf(focus, pointer);
    if (selection.count == 0) {
        selection = selectionOf(under, pointer);
    }
    // A menu after a drop (rule 2.32): its hollow ring goes around the item
    // the files were dropped on, not around the dragged ones, which stay
    // selected where they came from. Dropped on a view's empty space, there
    // is no item: the pie opens whole at the pointer, where the drop was.
    if (drop) {
        selection.item = *drop;
        qCInfo(lcBridge, "tick-tock Qt bridge: a menu after a drop: %s", drop->isNull() ? "on empty space" : "around the item dropped on");
        return selection;
    }
    // A text selection is what the menu is for too: the pie opens as a
    // hollow ring around it (rule 2.32, "over selections").
    if (selection.count == 0 && selection.item.isNull()) {
        // The text itself goes as the selection's name, for the
        // text-selection pie's Search (Look up).
        for (QWidget *w : {focus, under}) {
            const TextSelection text = textSelectionOf(w);
            if (!text.rect.isNull() || !text.text.isEmpty()) {
                selection.item = text.rect;
                if (!text.text.isEmpty()) {
                    selection.names = {text.text};
                    selection.count = 1;
                }
                break;
            }
        }
    }
    return selection;
}

/// Where a menu opened from the keyboard belongs (rule 2.18: at the focused
/// item or text caret), in `widget`'s window's coordinates: the text caret
/// when the widget takes text, else the focused accessible item (an item
/// view's current item), else, when the focus ends at a view with no current
/// item, its first selected item, else the widget itself.
QRect keyboardAnchor(QWidget *widget)
{
    QWidget *top = widget->window();
    if (widget->testAttribute(Qt::WA_InputMethodEnabled)) {
        QInputMethodQueryEvent query(Qt::ImCursorRectangle);
        QCoreApplication::sendEvent(widget, &query);
        const QRect caret = query.value(Qt::ImCursorRectangle).toRect();
        if (caret.height() > 0) {
            return QRect(widget->mapTo(top, caret.topLeft()), caret.size().expandedTo(QSize(1, 1)));
        }
    }
    QAccessibleInterface *iface = QAccessible::queryAccessibleInterface(widget);
    QAccessibleInterface *deepest = nullptr;
    for (int depth = 0; iface && depth < 6; ++depth) {
        QAccessibleInterface *next = iface->focusChild();
        if (!next || next == iface) {
            break;
        }
        settleView(next);
        deepest = iface = next;
    }
    if (deepest) {
        // A view that does not say which item is current (Dolphin's): its
        // current item when that is selected, else the first selected.
        const QRect r = readSelection(deepest, std::nullopt, 0).item;
        if (!r.isNull()) {
            return QRect(top->mapFromGlobal(r.topLeft()), r.size());
        }
    }
    if (deepest && deepest->rect().isValid()) {
        const QRect r = deepest->rect(); // global, as Qt knows it
        return QRect(top->mapFromGlobal(r.topLeft()), r.size());
    }
    return QRect(widget->mapTo(top, QPoint(0, 0)), widget->size());
}

bool hostPresent()
{
    QDBusConnectionInterface *bus = QDBusConnection::sessionBus().interface();
    return bus && bus->isServiceRegistered(hostService);
}

// Set while the last right press had Shift and no menu has been shown for it.
// Apps may show the menu after the buttons and Shift are let go (on the
// release, or later), so the press is what says it.
QElapsedTimer shiftRightPress;
constexpr int shiftPressLastsMs = 2000;

bool isModifierKey(int key)
{
    return key == Qt::Key_Shift || key == Qt::Key_Control || key == Qt::Key_Alt || key == Qt::Key_AltGr || key == Qt::Key_Meta;
}

void noteInput(const QEvent *event)
{
    // A new press, key or context menu: whatever menu comes next is not the
    // last drop's.
    if (event->type() == QEvent::MouseButtonPress || event->type() == QEvent::MouseButtonDblClick || event->type() == QEvent::ContextMenu
        || (event->type() == QEvent::KeyPress && !isModifierKey(static_cast<const QKeyEvent *>(event)->key()))) {
        lastDrop.when.invalidate();
    }
    if (event->type() == QEvent::MouseButtonPress || event->type() == QEvent::MouseButtonDblClick) {
        const auto *e = static_cast<const QMouseEvent *>(event);
        if (e->button() == Qt::RightButton && (e->modifiers() & Qt::ShiftModifier)) {
            shiftRightPress.start();
        } else {
            shiftRightPress.invalidate();
        }
    } else if (event->type() == QEvent::KeyPress) {
        const int key = static_cast<const QKeyEvent *>(event)->key();
        if (key != Qt::Key_Shift) {
            shiftRightPress.invalidate(); // a menu from the keyboard
        }
    }
}
} // namespace

QString toDBusLabel(const QString &text)
{
    return dbusLabel(text);
}

bool contextPieHostPresent()
{
    return hostPresent();
}

bool classicListAsked()
{
    const bool pressed = shiftRightPress.isValid() && !shiftRightPress.hasExpired(shiftPressLastsMs);
    shiftRightPress.invalidate(); // one menu for one press
    return pressed
        || ((QGuiApplication::mouseButtons() & Qt::RightButton) && (QGuiApplication::queryKeyboardModifiers() & Qt::ShiftModifier));
}

void registerTypes()
{
    qDBusRegisterMetaType<LayoutItem>();
    qDBusRegisterMetaType<QList<QStringList>>(); // aas: an item's shortcut
    qDBusRegisterMetaType<ItemProperties>();
    qDBusRegisterMetaType<QList<ItemProperties>>();
}

// ---- MenuExport ---------------------------------------------------------

MenuExport::MenuExport(QMenu *menu, QObject *parent)
    : QObject(parent)
    , m_menu(menu)
{
    // What an app fills in or changes late (rule 2.23: Dolphin's Activities,
    // "Loading…" until they are read) reaches the host, which has the pie open.
    m_changed.setSingleShot(true);
    m_changed.setInterval(30);
    m_changed.callOnTimeout(this, [this] {
        ++m_revision;
        Q_EMIT LayoutUpdated(m_revision, 0);
    });
}

bool MenuExport::eventFilter(QObject *watched, QEvent *event)
{
    switch (event->type()) {
    case QEvent::ActionAdded:
    case QEvent::ActionRemoved:
    case QEvent::ActionChanged:
        if (!m_changed.isActive()) {
            m_changed.start();
        }
        break;
    default:
        break;
    }
    return QObject::eventFilter(watched, event);
}

QString MenuExport::textDirection() const
{
    return QGuiApplication::layoutDirection() == Qt::RightToLeft ? u"rtl"_s : u"ltr"_s;
}

int MenuExport::idFor(QAction *action)
{
    const auto it = m_ids.constFind(action);
    if (it != m_ids.constEnd()) {
        return *it;
    }
    const int id = m_nextId++;
    m_ids.insert(action, id);
    m_actions.insert(id, action);
    return id;
}

QVariantMap MenuExport::propertiesOf(QAction *a) const
{
    QVariantMap p;
    if (a->isSeparator()) {
        p[u"type"_s] = u"separator"_s;
        if (!a->text().isEmpty()) {
            p[u"label"_s] = dbusLabel(a->text()); // a named section
        }
        return p;
    }
    p[u"label"_s] = dbusLabel(a->text());
    if (!a->objectName().isEmpty()) {
        p[u"x-ticktock-name"_s] = a->objectName(); // the stable key (docs/translation.md)
    }
    if (!a->icon().name().isEmpty()) {
        p[u"icon-name"_s] = a->icon().name();
    }
    // The app the entry starts ("Open with Kate", a launcher with a borrowed
    // or no icon), as its desktop file id: its slice shows that app's icon.
    if (const QString app = contextpies::desktopIdOf(contextpies::appOfAction(a)); !app.isEmpty()) {
        p[u"x-ticktock-app"_s] = app;
    }
    // Its shortcut, as DBusMenu has it: the pie shows it in the hub, the list
    // on the right, and it works while they are open (rules 1.11, 2.34, 2.42).
    if (const QKeySequence keys = a->shortcut(); !keys.isEmpty() && keys.count() == 1) {
        const QKeyCombination c = keys[0];
        QStringList combination;
        for (const auto &[modifier, name] : {std::pair{Qt::ControlModifier, u"Control"_s}, {Qt::AltModifier, u"Alt"_s}, {Qt::ShiftModifier, u"Shift"_s},
                                             {Qt::MetaModifier, u"Super"_s}}) {
            if (c.keyboardModifiers() & modifier) {
                combination << name;
            }
        }
        combination << QKeySequence(c.key()).toString(QKeySequence::PortableText);
        p[u"shortcut"_s] = QVariant::fromValue(QList<QStringList>{combination});
    }
    if (!a->isEnabled()) {
        p[u"enabled"_s] = false;
    }
    if (!a->isVisible()) {
        p[u"visible"_s] = false;
    }
    if (a->isCheckable()) {
        const QActionGroup *g = a->actionGroup();
        p[u"toggle-type"_s] = g && g->exclusionPolicy() != QActionGroup::ExclusionPolicy::None ? u"radio"_s : u"checkmark"_s;
        p[u"toggle-state"_s] = a->isChecked() ? 1 : 0;
    }
    if (a->menu()) {
        p[u"children-display"_s] = u"submenu"_s;
    }
    return p;
}

LayoutItem MenuExport::layoutOf(QMenu *menu, int id, int depth)
{
    LayoutItem item;
    item.id = id;
    if (id != 0) {
        item.properties = propertiesOf(m_actions.value(id));
    } else {
        item.properties[u"children-display"_s] = u"submenu"_s;
        if (!m_item.isNull()) {
            item.properties[u"x-ticktock-target"_s] = u"%1,%2,%3,%4"_s.arg(m_item.x()).arg(m_item.y()).arg(m_item.width()).arg(m_item.height());
        }
        if (!m_anchor.isNull()) {
            // "x,y,width,height": a string, which D-Bus carries as is.
            item.properties[u"x-ticktock-anchor"_s] = u"%1,%2,%3,%4"_s.arg(m_anchor.x()).arg(m_anchor.y()).arg(m_anchor.width()).arg(m_anchor.height());
        }
        if (m_list) {
            item.properties[u"x-ticktock-form"_s] = u"list"_s;
        }
        if (m_held) {
            item.properties[u"x-ticktock-held"_s] = u"%1,%2"_s.arg(m_held->x()).arg(m_held->y());
        }
        if (!m_link.isEmpty()) {
            item.properties[u"x-ticktock-link"_s] = m_link;
        }
        if (m_selectionCount > 0) {
            item.properties[u"x-ticktock-selection"_s] = m_selection;
            item.properties[u"x-ticktock-selection-count"_s] = m_selectionCount;
        }
    }
    if (!menu || depth == 0) {
        return item;
    }
    menu->installEventFilter(this); // once: again only moves it
    for (QAction *a : menu->actions()) {
        const int childId = idFor(a);
        item.children << layoutOf(a->menu(), childId, depth < 0 ? -1 : depth - 1);
    }
    return item;
}

uint MenuExport::GetLayout(int parentId, int recursionDepth, const QStringList &, LayoutItem &layout)
{
    if (parentId == 0) {
        layout = layoutOf(m_menu, 0, recursionDepth);
    } else {
        QAction *a = m_actions.value(parentId);
        layout = layoutOf(a ? a->menu() : nullptr, parentId, recursionDepth);
    }
    return m_revision;
}

void MenuExport::setList(bool list)
{
    m_list = list;
    if (list && m_menu) {
        // Shift asks for the list here, but an app may have its own meaning
        // for it: Dolphin shows Delete, for good, in place of Move to Trash
        // while Shift is down, and changes it back as it is let go, which its
        // menu hears from its own key events. The list is the menu as it is
        // without Shift (the maintainer, 2026-12-18), so the menu hears that
        // now. Delete stays where KDE's setting puts it beside the Trash.
        QKeyEvent released(QEvent::KeyRelease, Qt::Key_Shift, Qt::NoModifier);
        QCoreApplication::sendEvent(m_menu, &released);
    }
}

QList<ItemProperties> MenuExport::GetGroupProperties(const QList<int> &ids, const QStringList &)
{
    QList<ItemProperties> out;
    for (const int id : ids) {
        if (QAction *a = m_actions.value(id)) {
            out << ItemProperties{id, propertiesOf(a)};
        }
    }
    return out;
}

QDBusVariant MenuExport::GetProperty(int id, const QString &name)
{
    QAction *a = m_actions.value(id);
    return QDBusVariant(a ? propertiesOf(a).value(name) : QVariant());
}

void MenuExport::Event(int id, const QString &eventId, const QDBusVariant &, uint)
{
    if (eventId == u"clicked"_s) {
        QAction *a = m_actions.value(id);
        if (!a || !a->isEnabled() || a->menu()) {
            return;
        }
        if (a->isCheckable()) {
            // A flip slice (rule 2.26): the pie stays open, the menu too.
            a->trigger();
            return;
        }
        // Once the app has the keyboard back from the pie, or the clipboard
        // is not offered to it (keyboardback.h). The host sends the click
        // when KWin has given it back; the app may not have read that yet.
        afterKeyboardBack(this, [this, action = QPointer<QAction>(a)] {
            if (action && action->isEnabled() && onChosen) {
                onChosen(action);
            }
        });
    } else if (eventId == u"closed"_s && id == 0) {
        if (onDismissed) {
            onDismissed();
        }
    }
}

bool MenuExport::AboutToShow(int id)
{
    if (id == 0 && m_menu) {
        // Some entries read what is in their menu once they are hovered, and
        // say "Loading…" there meanwhile (the Activities in Dolphin's menu).
        // A pie shows what is inside at once, so they start now; what they
        // find comes as a change (eventFilter()).
        const auto entries = m_menu->actions();
        for (QAction *entry : entries) {
            if (entry->menu() && entry->isEnabled() && entry->menu()->actions().size() == 1) {
                entry->hover();
            }
        }
        return false;
    }
    QAction *a = m_actions.value(id);
    QMenu *sub = id == 0 ? nullptr : (a ? a->menu() : nullptr);
    if (!sub) {
        return false;
    }
    const auto before = sub->actions();
    Q_EMIT sub->aboutToShow(); // late content (rule 2.23)
    if (sub->actions() == before) {
        return false;
    }
    ++m_revision;
    Q_EMIT LayoutUpdated(m_revision, id);
    return true;
}

// ---- MenuBridge ---------------------------------------------------------

MenuBridge::MenuBridge(QObject *parent)
    : QObject(parent)
{
    registerTypes();
    if (QCoreApplication *app = QCoreApplication::instance()) {
        app->installEventFilter(this);
    }
    // The Context slice's way in (rule 1.5): the host asks this app for its
    // context menu at a point (contextservice.h).
    (new ContextService(this))->registerLater();
}

namespace
{
bool isQuickMenu(const QObject *o)
{
    for (const QMetaObject *m = o->metaObject(); m; m = m->superClass()) {
        if (qstrcmp(m->className(), "QQuickMenu") == 0) {
            return true;
        }
    }
    return false;
}
bool isQuickWindow(const QObject *o)
{
    for (const QMetaObject *m = o->metaObject(); m; m = m->superClass()) {
        if (qstrcmp(m->className(), "QQuickWindow") == 0) {
            return true;
        }
    }
    return false;
}
bool isQuickWidget(const QObject *o)
{
    for (const QMetaObject *m = o->metaObject(); m; m = m->superClass()) {
        if (qstrcmp(m->className(), "QQuickWidget") == 0) {
            return true;
        }
    }
    return false;
}
} // namespace

/// Qt Quick Controls menus drawn in the window (Popup.Item, the default:
/// Kirigami's and Plasma's text field menus) that a right-press or the Menu
/// key just opened: each is closed before it is drawn and opened again as
/// Popup.Native, which this theme turns into a pie (platformmenu.h). Only
/// such menus change, so a window's other menus (a hamburger menu, a combo
/// box) stay as they are (live walk LW-75).
void MenuBridge::quickMenusAsPies()
{
    if (!hostPresent() || qEnvironmentVariable("TICKTOCK_QTBRIDGE_QUICK") == u"0"_s) {
        return;
    }
    constexpr int native = 2; // Popup.Native (Qt 6.8)
    // Every Qt Quick scene of the app: its Qt Quick windows, offscreen ones
    // included, and its QQuickWidgets (System Settings' sidebar, where the
    // search field is: live walk LW-75, round 19), whose QML objects hang
    // under the widget rather than under a window.
    QList<QObject *> objects;
    // An open popup's item sits in its window's overlay, and the popup is
    // that item's QObject parent: so a menu with no QObject parent of its
    // own (a QML singleton, as Plasma's text field menu is) is found too.
    const std::function<void(QQuickItem *)> walk = [&](QQuickItem *item) {
        for (QQuickItem *child : item->childItems()) {
            if (child->parent() && isQuickMenu(child->parent())) {
                objects << child->parent();
            }
            walk(child);
        }
    };
    for (QWindow *w : QGuiApplication::allWindows()) {
        if (auto *quick = qobject_cast<QQuickWindow *>(w)) {
            objects += w->findChildren<QObject *>();
            if (quick->contentItem()) {
                walk(quick->contentItem());
            }
        }
    }
    if (qobject_cast<QApplication *>(QCoreApplication::instance())) {
        for (QWidget *w : QApplication::allWidgets()) {
            if (isQuickWidget(w)) {
                objects += w->findChildren<QObject *>();
            }
        }
    }
    QSet<QObject *> seen;
    for (QObject *o : std::as_const(objects)) {
        if (seen.contains(o)) {
            continue;
        }
        seen.insert(o);
        // visible, not opened: opened waits for the enter transition.
        if (!isQuickMenu(o) || !o->property("visible").toBool()) {
            continue;
        }
        const QVariant type = o->property("popupType");
        if (!type.isValid() || type.toInt() == native) {
            continue;
        }
        if (o->property("tickTockExported").toBool()) {
            continue; // already given to the host, still open under its pie
        }
        if (qobject_cast<QApplication *>(QCoreApplication::instance())) {
            exportQuickMenu(o);
            continue;
        }
        // A Qt Quick app without Qt Widgets: closed and opened again as a
        // native menu (platformmenu.h), but only when it knows the item it
        // was opened on: popup() with no parent crashes in Qt (a singleton
        // menu, such as Plasma's text field menu, has none once closed).
        QQuickItem *parent = qobject_cast<QQuickItem *>(o->property("parent").value<QObject *>());
        if (!parent) {
            continue;
        }
        qCInfo(lcBridge, "tick-tock Qt bridge: a Qt Quick menu drawn in the window: opened again as a native one (a pie)");
        o->setProperty("exit", QVariant::fromValue<QObject *>(nullptr));
        QMetaObject::invokeMethod(o, "close");
        const auto reopen = std::make_shared<std::function<void(int)>>();
        *reopen = [menu = QPointer<QObject>(o), item = QPointer<QQuickItem>(parent), reopen](int tries) {
            if (!menu || !item) {
                return;
            }
            if (menu->property("visible").toBool() && tries > 0) {
                QTimer::singleShot(10, menu, [reopen, tries] {
                    (*reopen)(tries - 1);
                });
                return;
            }
            menu->setProperty("popupType", native);
            QMetaObject::invokeMethod(menu, "popup", Q_ARG(QQuickItem *, item.data()));
        };
        (*reopen)(50);
    }
}

namespace
{
/// The open Qt Quick menu's items as QActions in `into` (submenus as
/// submenus): each action clicks its item (QQuickAbstractButton::click(),
/// Qt 6.8), which runs the item's own handlers and closes the menu as a
/// click would.
void mirrorQuickMenu(QObject *menu, QMenu *into)
{
    const int count = menu->property("count").toInt();
    for (int i = 0; i < count; ++i) {
        QQuickItem *item = nullptr;
        QMetaObject::invokeMethod(menu, "itemAt", Q_RETURN_ARG(QQuickItem *, item), Q_ARG(int, i));
        if (!item || !item->isVisible()) {
            continue;
        }
        bool separator = false;
        for (const QMetaObject *m = item->metaObject(); m; m = m->superClass()) {
            separator = separator || qstrcmp(m->className(), "QQuickMenuSeparator") == 0;
        }
        if (separator) {
            into->addSeparator();
            continue;
        }
        QString iconName;
        const QVariant icon = item->property("icon");
        if (const QMetaObject *gadget = icon.metaType().metaObject()) {
            const int at = gadget->indexOfProperty("name");
            if (at >= 0) {
                iconName = gadget->property(at).readOnGadget(icon.constData()).toString();
            }
        }
        const QString text = item->property("text").toString();
        if (QObject *sub = item->property("subMenu").value<QObject *>()) {
            QMenu *subMenu = into->addMenu(QIcon::fromTheme(iconName), text);
            mirrorQuickMenu(sub, subMenu);
            continue;
        }
        QAction *a = into->addAction(QIcon::fromTheme(iconName), text);
        a->setEnabled(item->property("enabled").toBool());
        if (item->property("checkable").toBool()) {
            a->setCheckable(true);
            a->setChecked(item->property("checked").toBool());
        }
        QObject::connect(a, &QAction::triggered, item, [item = QPointer<QQuickItem>(item)] {
            if (item) {
                QMetaObject::invokeMethod(item, "click");
            }
        });
    }
}
} // namespace

/// A Qt Quick menu drawn in the window, open now: it stays open but hidden
/// while its items go to the host as any context menu (a pie, or the
/// themed list with Shift held). A choice clicks the item; a dismissal
/// dismisses the menu; when the host does not take it, it shows again (live
/// walk LW-75; round 19 found System Settings' and Discover's).
void MenuBridge::exportQuickMenu(QObject *menu)
{
    qCInfo(lcBridge, "tick-tock Qt bridge: a Qt Quick menu drawn in the window: its items as a pie");
    menu->setProperty("tickTockExported", true);
    // Hidden while the pie shows: a menu shown as its own window
    // (Popup.Window) keeps its window, so its content and background go too.
    const qreal opacity = menu->property("opacity").toReal();
    menu->setProperty("opacity", 0.0);
    QPointer<QQuickItem> content = qobject_cast<QQuickItem *>(menu->property("contentItem").value<QObject *>());
    QPointer<QQuickItem> background = qobject_cast<QQuickItem *>(menu->property("background").value<QObject *>());
    for (QQuickItem *i : {content.data(), background.data()}) {
        if (i) {
            i->setOpacity(0.0);
        }
    }
    auto *proxy = new QMenu;
    mirrorQuickMenu(menu, proxy);
    auto *exported = new MenuExport(proxy, this);
    exported->setList(classicListAsked());
    const QString path = u"/org/ticktock/qtbridge/quickmenu%1"_s.arg(++m_count);
    QDBusConnection bus = QDBusConnection::sessionBus();
    bus.registerObject(path, exported, QDBusConnection::ExportAllSlots | QDBusConnection::ExportScriptableSignals);
    const auto finish = [exported, proxy, path, menu = QPointer<QObject>(menu), opacity, content, background](bool showAgain) {
        QDBusConnection::sessionBus().unregisterObject(path);
        exported->deleteLater();
        proxy->deleteLater();
        for (QQuickItem *i : {content.data(), background.data()}) {
            if (i) {
                i->setOpacity(1.0);
            }
        }
        if (menu) {
            menu->setProperty("tickTockExported", false);
            menu->setProperty("opacity", opacity);
            if (!showAgain) {
                QMetaObject::invokeMethod(menu, "dismiss", Qt::QueuedConnection);
            }
        }
    };
    exported->onChosen = [finish](QAction *action) {
        action->trigger(); // clicks the item: its handlers run, the menu closes
        finish(false);
    };
    exported->onDismissed = [finish] {
        finish(false);
    };
    QString title;
    if (QWidget *w = QApplication::activeWindow()) {
        title = w->windowTitle();
    }
    const QString app = QGuiApplication::desktopFileName().isEmpty() ? QCoreApplication::applicationName() : QGuiApplication::desktopFileName();
    QDBusMessage call = QDBusMessage::createMethodCall(hostService, u"/ContextPies"_s, hostService, u"ShowMenu"_s);
    call << bus.baseService() << path << app << title << u"qmenu"_s << -1 << -1;
    auto *watcher = new QDBusPendingCallWatcher(bus.asyncCall(call, 3000), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [finish](QDBusPendingCallWatcher *w) {
        const QDBusPendingReply<bool> reply = *w;
        w->deleteLater();
        if (!(reply.isValid() && reply.value())) {
            finish(true); // not taken: the app's own menu after all
        }
    });
}

bool MenuBridge::eventFilter(QObject *watched, QEvent *event)
{
    // Qt on Wayland makes two events of one Menu key press: the context menu
    // event, then the key press, which a popup menu would get. A menu open as
    // a pie is no popup of this app, so the press went on to the window, and
    // KDE's main windows (KMainWindow::keyPressEvent) answer it with a context
    // menu event of their own: the pie opened twice (Dolphin).
    if (m_openMenu && event->type() == QEvent::KeyPress && static_cast<QKeyEvent *>(event)->key() == Qt::Key_Menu) {
        return true;
    }
    noteInput(event);
    m_stroke.note(watched, event);
    if (event->type() == QEvent::Drop) {
        noteDrop(watched, static_cast<const QDropEvent *>(event));
    }
    // A right-press, or the Menu key, in a Qt Quick window or a QQuickWidget
    // may open a menu drawn in the scene: once the event is handled, it
    // opens as a pie.
    const bool quick = isQuickWindow(watched) || isQuickWidget(watched);
    if (quick
        && ((event->type() == QEvent::MouseButtonPress || event->type() == QEvent::MouseButtonRelease)
                && static_cast<QMouseEvent *>(event)->button() == Qt::RightButton
            || event->type() == QEvent::KeyPress && static_cast<QKeyEvent *>(event)->key() == Qt::Key_Menu)) {
        // Again a little later: a menu created on first use (a QML
        // singleton) or shown as its own window opens a moment after.
        for (const int ms : {0, 60, 160, 320, 600}) {
            QTimer::singleShot(ms, this, [this] {
                quickMenusAsPies();
            });
        }
    }
    // Shift+F10 is the keyboard's context menu key too (rule 2.18), but Qt
    // turns only the Menu key into a context menu event. When nothing took
    // it as a shortcut (a KDE app such as Dolphin binds it itself), the
    // focused widget gets the same keyboard context menu event the Menu key
    // would give it, at its focused item (audit F-03).
    if (event->type() == QEvent::KeyPress) {
        const auto *k = static_cast<const QKeyEvent *>(event);
        QWidget *focus = QApplication::focusWidget();
        if (k->key() == Qt::Key_F10 && k->modifiers() == Qt::ShiftModifier && !k->isAutoRepeat() && focus && watched == focus && hostPresent()) {
            const QPoint at = focus->mapFrom(focus->window(), keyboardAnchor(focus).center());
            QContextMenuEvent menu(QContextMenuEvent::Keyboard, at, focus->mapToGlobal(at), Qt::NoModifier);
            menu.setAccepted(false);
            QApplication::sendEvent(focus, &menu);
            if (menu.isAccepted()) {
                return true;
            }
        }
    }
    // Every QMenu is polished before its first showing; follow its openings.
    if (event->type() == QEvent::ContextMenu) {
        auto *e = static_cast<QContextMenuEvent *>(event);
        auto *w = qobject_cast<QWidget *>(watched);
        // From the keyboard, the event goes to the focused widget first, then
        // (as copies) to its parents, which must not replace it.
        if (e->reason() != QContextMenuEvent::Keyboard) {
            m_keyboardTarget.clear();
            if (w && !m_askedOf) { // its parents get copies of the event
                m_askedOf = w;
                m_askedAt = e->globalPos();
            }
        } else if (w && (w == QApplication::focusWidget() || !QApplication::focusWidget())) {
            m_keyboardTarget = w;
        }
        // Once the event is handled: a menu it popped up that never came
        // through aboutToShow() (live walk, Kate's text area) is caught here.
        QTimer::singleShot(0, this, [this] {
            catchShownMenu();
            m_askedOf.clear();
        });
    }
    // Every QMenu, once, before it can show: at its first action (KTextEditor
    // builds a new menu and pops it up at once, and Qt emits aboutToShow
    // inside popup(), before the menu's first Polish), else at its Polish.
    if (event->type() == QEvent::Polish || event->type() == QEvent::ActionAdded) {
        auto *menu = qobject_cast<QMenu *>(watched);
        if (menu && !menu->property("tickTockHooked").toBool()) {
            menu->setProperty("tickTockHooked", true);
            connect(menu, &QMenu::aboutToShow, this, [this, guard = QPointer<QMenu>(menu)] {
                if (guard) {
                    aboutToShow(guard);
                }
            });
        }
    }
    return QObject::eventFilter(watched, event);
}

bool MenuBridge::isContextMenu(QMenu *menu)
{
    // Not a submenu of an open menu, and not a menu bar's menu.
    if (QApplication::activePopupWidget()) {
        return false;
    }
    for (QObject *o : menu->menuAction()->associatedObjects()) {
        if (qobject_cast<QMenuBar *>(o) || qobject_cast<QMenu *>(o)) {
            return false;
        }
    }
    return true;
}

/// A context menu shown with popup() that the bridge did not see open
/// (aboutToShow() never ran for it: KTextEditor's text area in Kate, live
/// walk 2026-12-10): it is closed and its actions go to the host as any
/// context menu (a pie, or the themed list with Shift held); a choice
/// triggers the action. When the host does not take it, it shows again.
void MenuBridge::catchShownMenu()
{
    auto *menu = qobject_cast<QMenu *>(QApplication::activePopupWidget());
    if (!menu || menu == m_handledMenu || menu->testAttribute(Qt::WA_DontShowOnScreen) || !isContextMenuOf(menu) || !hostPresent()) {
        m_handledMenu.clear();
        return;
    }
    m_handledMenu.clear();
    qCInfo(lcBridge, "tick-tock Qt bridge: a context menu shown without the bridge: its actions as a pie");
    const QPoint at = menu->pos();
    menu->hide();
    auto *exported = new MenuExport(menu, this);
    const Selection selection = menuSelection(!m_keyboardTarget.isNull(), m_askedOf, m_askedAt);
    exported->setSelection(selection.names, selection.count, selection.item);
    exported->setList(classicListAsked());
    const QString path = u"/org/ticktock/qtbridge/menu%1"_s.arg(++m_count);
    exported->setHeld(m_stroke.pressedAt());
    m_stroke.follow(path);
    QDBusConnection bus = QDBusConnection::sessionBus();
    bus.registerObject(path, exported, QDBusConnection::ExportAllSlots | QDBusConnection::ExportScriptableSignals);
    m_openMenu = exported;
    const auto finish = [this, exported, path] {
        if (m_openMenu == exported) {
            m_openMenu.clear();
        }
        QDBusConnection::sessionBus().unregisterObject(path);
        exported->deleteLater();
    };
    exported->onChosen = [finish](QAction *action) {
        action->trigger();
        finish();
    };
    exported->onDismissed = finish;
    QString title;
    if (QWidget *w = QApplication::activeWindow()) {
        title = w->windowTitle();
    }
    const QString app = QGuiApplication::desktopFileName().isEmpty() ? QCoreApplication::applicationName() : QGuiApplication::desktopFileName();
    QDBusMessage call = QDBusMessage::createMethodCall(hostService, u"/ContextPies"_s, hostService, u"ShowMenu"_s);
    call << bus.baseService() << path << app << title << u"qmenu"_s << -1 << -1;
    auto *watcher = new QDBusPendingCallWatcher(bus.asyncCall(call, 3000), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [finish, menu = QPointer<QMenu>(menu), at](QDBusPendingCallWatcher *w) {
        const QDBusPendingReply<bool> reply = *w;
        w->deleteLater();
        if (!(reply.isValid() && reply.value())) {
            finish();
            if (menu) {
                menu->popup(at); // not taken: the app's own menu after all
            }
        }
    });
}

bool MenuBridge::isContextMenuOf(QMenu *menu)
{
    for (QObject *o : menu->menuAction()->associatedObjects()) {
        if (qobject_cast<QMenuBar *>(o) || (qobject_cast<QMenu *>(o) && o != menu)) {
            return false;
        }
    }
    return true;
}

void MenuBridge::aboutToShow(QMenu *menu)
{
    m_handledMenu = menu; // seen: catchShownMenu() leaves it alone
    menu->setAttribute(Qt::WA_DontShowOnScreen, false);
    if (!isContextMenu(menu) || !hostPresent()) {
        qCInfo(lcBridge, "tick-tock Qt bridge: %s: the app's own menu", isContextMenu(menu) ? "no host" : "not a context menu");
        if (isContextMenu(menu)) {
            m_keyboardTarget.clear();
        }
        return; // the app's own list, as always
    }

    auto *exported = new MenuExport(menu, this);
    const Selection selection = menuSelection(!m_keyboardTarget.isNull(), m_askedOf, m_askedAt);
    exported->setSelection(selection.names, selection.count, selection.item);
    exported->setList(classicListAsked());
    QString link = linkOf(QApplication::widgetAt(QCursor::pos()));
    if (link.isEmpty()) {
        link = linkOf(QApplication::focusWidget());
    }
    exported->setLink(link);
    if (m_keyboardTarget) {
        exported->setAnchor(keyboardAnchor(m_keyboardTarget));
        qCInfo(lcBridge, "tick-tock Qt bridge: opened from the keyboard, at the focused item");
    }
    const std::optional<QPoint> held = m_keyboardTarget ? std::nullopt : m_stroke.pressedAt();
    m_keyboardTarget.clear();
    const QString path = u"/org/ticktock/qtbridge/menu%1"_s.arg(++m_count);
    exported->setHeld(held);
    if (held) {
        m_stroke.follow(path);
    }
    QDBusConnection bus = QDBusConnection::sessionBus();
    bus.registerObject(path, exported, QDBusConnection::ExportAllSlots | QDBusConnection::ExportAllProperties | QDBusConnection::ExportScriptableSignals);
    m_openMenu = exported;
    const auto finish = [this, exported, path] {
        if (m_openMenu == exported) {
            m_openMenu.clear();
        }
        QDBusConnection::sessionBus().unregisterObject(path);
        exported->deleteLater();
    };

    QString title;
    if (QWidget *w = QApplication::activeWindow()) {
        title = w->windowTitle();
    }
    const QString app = QGuiApplication::desktopFileName().isEmpty() ? QCoreApplication::applicationName() : QGuiApplication::desktopFileName();
    QDBusMessage call = QDBusMessage::createMethodCall(hostService, u"/ContextPies"_s, hostService, u"ShowMenu"_s);
    // x, y = -1: at the pointer. A Wayland app does not know where on the
    // screen its window is; the host asks.
    call << bus.baseService() << path << app << title << u"qmenu"_s << -1 << -1;
    // Wait for the answer before the menu shows, still serving the host's
    // calls for the menu's layout (BlockWithGui runs the event loop). Only a
    // pie that really opened replaces the menu: when the host refuses, does
    // not answer or fails, the app's own menu opens as always.
    const QDBusMessage reply = bus.call(call, QDBus::BlockWithGui, 3000);
    const bool opened = reply.type() == QDBusMessage::ReplyMessage && !reply.arguments().isEmpty() && reply.arguments().first().toBool();
    qCInfo(lcBridge, "tick-tock Qt bridge: context menu %s", opened ? "opened as a pie" : "kept: the pie did not open");
    if (!opened) {
        if (reply.type() == QDBusMessage::ErrorMessage) {
            qWarning("tick-tock Qt bridge: no context pie (%s); the app's own menu opens", qPrintable(reply.errorMessage()));
        }
        finish();
        return;
    }
    menu->setAttribute(Qt::WA_DontShowOnScreen, true);
    exported->onChosen = [menu = QPointer<QMenu>(menu)](QAction *action) {
        // exec() returns the chosen action as the app expects.
        if (menu) {
            menu->setActiveAction(action);
            QKeyEvent press(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier);
            QCoreApplication::sendEvent(menu, &press);
        }
    };
    exported->onDismissed = [menu = QPointer<QMenu>(menu)] {
        if (menu) {
            menu->close();
        }
    };
    connect(menu, &QMenu::aboutToHide, exported, finish, Qt::SingleShotConnection);
}

} // namespace ticktock::qtbridge

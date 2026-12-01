// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "menubridge.h"

#include <QAction>
#include <QActionGroup>
#include <QAccessible>
#include <QApplication>
#include <QCursor>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMetaType>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QKeyEvent>
#include <QLoggingCategory>
#include <QMenu>
#include <QMenuBar>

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
std::pair<QStringList, int> selectionOf(QWidget *widget)
{
    QAccessibleInterface *iface = widget ? QAccessible::queryAccessibleInterface(widget) : nullptr;
    for (int depth = 0; iface && depth < 4; ++depth) {
        if (QAccessibleSelectionInterface *selection = iface->selectionInterface()) {
            const int count = selection->selectedItemCount();
            QStringList names;
            for (int i = 0; i < count && names.size() < MenuExport::maxSelectionNames; ++i) {
                if (QAccessibleInterface *item = selection->selectedItem(i)) {
                    names << item->text(QAccessible::Name);
                }
            }
            return {names, count};
        }
        QAccessibleInterface *next = iface->focusChild();
        if (!next || next == iface) {
            break;
        }
        iface = next;
    }
    return {};
}

std::pair<QStringList, int> menuSelection()
{
    auto selection = selectionOf(QApplication::focusWidget());
    if (selection.second == 0) {
        selection = selectionOf(QApplication::widgetAt(QCursor::pos()));
    }
    return selection;
}

bool hostPresent()
{
    QDBusConnectionInterface *bus = QDBusConnection::sessionBus().interface();
    return bus && bus->isServiceRegistered(hostService);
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

void registerTypes()
{
    qDBusRegisterMetaType<LayoutItem>();
    qDBusRegisterMetaType<ItemProperties>();
    qDBusRegisterMetaType<QList<ItemProperties>>();
}

// ---- MenuExport ---------------------------------------------------------

MenuExport::MenuExport(QMenu *menu, QObject *parent)
    : QObject(parent)
    , m_menu(menu)
{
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
        if (m_selectionCount > 0) {
            item.properties[u"x-ticktock-selection"_s] = m_selection;
            item.properties[u"x-ticktock-selection-count"_s] = m_selectionCount;
        }
    }
    if (!menu || depth == 0) {
        return item;
    }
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
        Q_EMIT chosen(a);
    } else if (eventId == u"closed"_s && id == 0) {
        Q_EMIT dismissed();
    }
}

bool MenuExport::AboutToShow(int id)
{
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
}

bool MenuBridge::eventFilter(QObject *watched, QEvent *event)
{
    // Every QMenu is polished before its first showing; follow its openings.
    if (event->type() == QEvent::Polish) {
        if (auto *menu = qobject_cast<QMenu *>(watched)) {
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

void MenuBridge::aboutToShow(QMenu *menu)
{
    menu->setAttribute(Qt::WA_DontShowOnScreen, false);
    if (!isContextMenu(menu) || !hostPresent()) {
        qCInfo(lcBridge, "tick-tock Qt bridge: %s: the app's own menu", isContextMenu(menu) ? "no host" : "not a context menu");
        return; // the app's own list, as always
    }

    auto *exported = new MenuExport(menu, this);
    const auto [names, count] = menuSelection();
    exported->setSelection(names, count);
    const QString path = u"/org/ticktock/qtbridge/menu%1"_s.arg(++m_count);
    QDBusConnection bus = QDBusConnection::sessionBus();
    bus.registerObject(path, exported, QDBusConnection::ExportAllSlots | QDBusConnection::ExportAllProperties | QDBusConnection::ExportScriptableSignals);
    const auto finish = [exported, path] {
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
    connect(exported, &MenuExport::chosen, menu, [menu](QAction *action) {
        // exec() returns the chosen action as the app expects.
        menu->setActiveAction(action);
        QKeyEvent press(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier);
        QCoreApplication::sendEvent(menu, &press);
    });
    connect(exported, &MenuExport::dismissed, menu, &QMenu::close);
    connect(menu, &QMenu::aboutToHide, exported, finish, Qt::SingleShotConnection);
}

} // namespace ticktock::qtbridge

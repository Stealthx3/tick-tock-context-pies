// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The Qt bridge's menu part (PROTOTYPE, docs/status.md "The Qt bridge"): Qt
// Widgets context menus become context pies. Qt Widgets never asks the
// platform theme for a popup menu (QMenu::popup and exec draw it as a
// widget), so the bridge catches each context QMenu in aboutToShow:
//
// 1. it keeps the menu off screen (Qt::WA_DontShowOnScreen), so exec()'s
//    event loop runs as the app expects but no popup surface appears;
// 2. it exports the menu over DBusMenu (com.canonical.dbusmenu) with each
//    QAction's objectName as the extra property "x-ticktock-name", the
//    stable key KXMLGUI apps give (case study p. 44), and the desktop file
//    id of the app an entry starts as "x-ticktock-app" (appofaction.h);
// 3. it asks the context pie host (org.ticktock.ContextPies ShowMenu) to open
//    the pie, the dynamic fallback pie of rule 2.17;
// 4. the choice comes back as a DBusMenu "clicked" event: the bridge makes
//    the action active and presses Return, so exec() returns it; "closed"
//    without a choice closes the menu (exec() returns null).
//
// With no host on the bus, the menu shows as always.

#pragma once

#include "heldstroke.h"

#include <functional>
#include <optional>

#include <QDBusArgument>
#include <QDBusVariant>
#include <QHash>
#include <QList>
#include <QObject>
#include <QPoint>
#include <QPointer>
#include <QWindow>
#include <QRect>
#include <QWidget>
#include <QTimer>
#include <QVariantMap>

#include <QAction>
#include <QMenu>

namespace ticktock::qtbridge
{

/// One node of a DBusMenu layout: (ia{sv}av).
struct LayoutItem {
    int id = 0;
    QVariantMap properties;
    QList<LayoutItem> children;
};

/// One item's properties for GetGroupProperties: (ia{sv}).
struct ItemProperties {
    int id = 0;
    QVariantMap properties;
};

/// The exported menu: com.canonical.dbusmenu on an object of its own.
class MenuExport : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "com.canonical.dbusmenu")
    Q_PROPERTY(uint Version READ version)
    Q_PROPERTY(QString TextDirection READ textDirection)
    Q_PROPERTY(QString Status READ status)

public:
    explicit MenuExport(QMenu *menu, QObject *parent = nullptr);

    uint version() const
    {
        return 3;
    }
    QString textDirection() const;
    QString status() const
    {
        return QStringLiteral("normal");
    }

    QMenu *menu() const
    {
        return m_menu;
    }
    /// What the menu was opened on: the selected items' names (at most
    /// maxSelectionNames) and how many are selected. The root carries them
    /// as x-ticktock-selection and x-ticktock-selection-count. `item`: the
    /// selected item the menu is for (the current one, else the first), in
    /// the window's coordinates, sent as x-ticktock-target
    /// ("x,y,width,height"), for a hollow ring around it (rule 2.32).
    void setSelection(const QStringList &names, int count, const QRect &item)
    {
        m_selection = names;
        m_selectionCount = count;
        m_item = item;
    }
    static constexpr int maxSelectionNames = 20;
    /// The link the menu is for (a text view's anchor under the pointer or
    /// at its cursor), sent on the root as x-ticktock-link. Empty: none.
    void setLink(const QString &link)
    {
        m_link = link;
    }
    /// Opened from the keyboard (rule 2.18): the focused item or text caret
    /// in the window's coordinates, sent on the root as x-ticktock-anchor
    /// ("x,y,width,height"). Null: opened at the pointer.
    void setAnchor(const QRect &anchor)
    {
        m_anchor = anchor;
    }
    /// The right button that asked for the menu is still down, pressed at this
    /// point of its window: x-ticktock-held ("x,y"). The pie opens there,
    /// and the host gets what the pointer does with it (heldstroke.h).
    void setHeld(std::optional<QPoint> held)
    {
        m_held = held;
    }
    /// As the themed classic list (classicListAsked()): x-ticktock-form "list".
    /// The menu then shows what it shows without Shift. Before it is read.
    void setList(bool list);

public Q_SLOTS:
    uint GetLayout(int parentId, int recursionDepth, const QStringList &propertyNames, ticktock::qtbridge::LayoutItem &layout);
    QList<ticktock::qtbridge::ItemProperties> GetGroupProperties(const QList<int> &ids, const QStringList &propertyNames);
    QDBusVariant GetProperty(int id, const QString &name);
    void Event(int id, const QString &eventId, const QDBusVariant &data, uint timestamp);
    bool AboutToShow(int id);

Q_SIGNALS:
    Q_SCRIPTABLE void LayoutUpdated(uint revision, int parent);

public:
    /// The host chose an action, or closed the pie without a choice. Plain
    /// callbacks, not signals: D-Bus relays an exported object's signals and
    /// logged "Cannot relay signal … Pointers are not supported" (as #105
    /// fixed for the Qt Quick native menus).
    std::function<void(QAction *action)> onChosen;
    std::function<void()> onDismissed;

protected:
    /// The app changed the menu or one inside it while the pie is open.
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    LayoutItem layoutOf(QMenu *menu, int id, int depth);
    QVariantMap propertiesOf(QAction *action) const;
    int idFor(QAction *action);

    QPointer<QMenu> m_menu;
    QStringList m_selection;
    QString m_link;
    QRect m_anchor;
    QRect m_item;
    bool m_list = false;
    std::optional<QPoint> m_held;
    int m_selectionCount = 0;
    QHash<int, QPointer<QAction>> m_actions;
    QHash<QAction *, int> m_ids;
    int m_nextId = 1;
    uint m_revision = 1;
    QTimer m_changed; ///< Several changes at once are one LayoutUpdated.
};

/// Watches the app's QMenus and hands context menus to the pie host.
class MenuBridge : public QObject
{
    Q_OBJECT

public:
    explicit MenuBridge(QObject *parent = nullptr);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void aboutToShow(QMenu *menu);
    void quickMenusAsPies();
    void catchShownMenu();
    static bool isContextMenuOf(QMenu *menu);
    QPointer<QMenu> m_handledMenu;
    void exportQuickMenu(QObject *menu);
    static bool isContextMenu(QMenu *menu);

    /// The widget a keyboard context menu event (the Menu key, Shift+F10)
    /// went to last; cleared by a mouse one and once a menu shows.
    QPointer<QWidget> m_keyboardTarget;
    QPointer<QWidget> m_askedOf; ///< The widget a pointer's context menu event went to, while it is handled.
    QPoint m_askedAt; ///< Its point, in global coordinates.

    HeldStroke m_stroke; ///< The right-press that asked for the menu, while it is down.

    /// The QMenu context menu open as a pie now; null when there is none.
    QPointer<MenuExport> m_openMenu;

    int m_count = 0;
};

void registerTypes();

/// Qt's '&' mnemonic as DBusMenu's '_' ("&&" is a literal '&', '_' doubles).
QString toDBusLabel(const QString &text);
/// The context pie host is on the session bus.
bool contextPieHostPresent();
/// The menu opening now asks for the themed classic list instead of the pie
/// (rule 2.41): a right-click with Shift held, read from the press (the menu
/// may open on the release or later), or the right button still down with
/// Shift. A Shift+F10 from the keyboard (rule 2.18) is neither. Answers once
/// per press. Sent on the root as x-ticktock-form.
bool classicListAsked();

} // namespace ticktock::qtbridge

Q_DECLARE_METATYPE(ticktock::qtbridge::LayoutItem)
Q_DECLARE_METATYPE(ticktock::qtbridge::ItemProperties)

QDBusArgument &operator<<(QDBusArgument &arg, const ticktock::qtbridge::LayoutItem &item);
const QDBusArgument &operator>>(const QDBusArgument &arg, ticktock::qtbridge::LayoutItem &item);
QDBusArgument &operator<<(QDBusArgument &arg, const ticktock::qtbridge::ItemProperties &item);
const QDBusArgument &operator>>(const QDBusArgument &arg, ticktock::qtbridge::ItemProperties &item);

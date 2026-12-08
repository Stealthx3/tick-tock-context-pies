// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// Qt Quick's native menus as context pies (PROTOTYPE). A Qt Quick Controls
// Menu with `popupType: Popup.Native` (and Qt's other native-menu users, such
// as Qt Labs Platform's Menu and Qt Quick's text-field context menus where
// they are native) asks the platform theme for a QPlatformMenu. The "kde"
// theme gives none, so Qt would show its own popup window. The Tick-Tock
// theme gives a PlatformMenu instead: its showPopup() exports it over
// DBusMenu, as MenuExport does for a QMenu, and asks the host for the pie.
//
// Only when the base theme gives no platform menu of its own (so the global
// menu bar and tray menus, which come from their own factories, are never
// touched), and only when the host is on the bus when the menu is first
// made. Limitation: once Qt has a native menu, a host that refuses it leaves
// no menu (Qt chose before it asked); it is logged.

#pragma once

#include "menubridge.h"

#include <QIcon>
#include <functional>
#include <QKeySequence>
#include <QList>
#include <QPointer>
#include <QRect>
#include <qpa/qplatformmenu.h>

namespace ticktock::qtbridge
{

class PlatformMenu;

class PlatformMenuItem : public QPlatformMenuItem
{
    Q_OBJECT

public:
    void setTag(quintptr tag) override
    {
        m_tag = tag;
    }
    quintptr tag() const override
    {
        return m_tag;
    }
    void setText(const QString &text) override
    {
        m_text = text;
    }
    void setIcon(const QIcon &icon) override
    {
        m_icon = icon;
    }
    void setMenu(QPlatformMenu *menu) override;
    void setVisible(bool visible) override
    {
        m_visible = visible;
    }
    void setIsSeparator(bool separator) override
    {
        m_separator = separator;
    }
    void setFont(const QFont &) override
    {
    }
    void setRole(MenuRole role) override
    {
        m_role = role;
    }
    void setCheckable(bool checkable) override
    {
        m_checkable = checkable;
    }
    void setChecked(bool checked) override
    {
        m_checked = checked;
    }
#if QT_CONFIG(shortcut)
    void setShortcut(const QKeySequence &shortcut) override
    {
        m_shortcut = shortcut;
    }
#endif
    void setEnabled(bool enabled) override
    {
        m_enabled = enabled;
    }
    void setIconSize(int) override
    {
    }

    QString text() const
    {
        return m_text;
    }
    QIcon icon() const
    {
        return m_icon;
    }
    PlatformMenu *menu() const;
    bool isVisible() const
    {
        return m_visible;
    }
    bool isSeparator() const
    {
        return m_separator;
    }
    bool isCheckable() const
    {
        return m_checkable;
    }
    bool isChecked() const
    {
        return m_checked;
    }
    bool isEnabled() const
    {
        return m_enabled;
    }

private:
    quintptr m_tag = 0;
    QString m_text;
    QIcon m_icon;
    QPointer<QPlatformMenu> m_menu;
    bool m_visible = true;
    bool m_separator = false;
    MenuRole m_role = TextHeuristicRole;
    bool m_checkable = false;
    bool m_checked = false;
    QKeySequence m_shortcut;
    bool m_enabled = true;
};

class PlatformMenu : public QPlatformMenu
{
    Q_OBJECT

public:
    void insertMenuItem(QPlatformMenuItem *item, QPlatformMenuItem *before) override;
    void removeMenuItem(QPlatformMenuItem *item) override;
    void syncMenuItem(QPlatformMenuItem *) override
    {
    }
    void syncSeparatorsCollapsible(bool) override
    {
    }
    void setTag(quintptr tag) override
    {
        m_tag = tag;
    }
    quintptr tag() const override
    {
        return m_tag;
    }
    void setText(const QString &text) override
    {
        m_text = text;
    }
    void setIcon(const QIcon &) override
    {
    }
    void setEnabled(bool enabled) override
    {
        m_enabled = enabled;
    }
    bool isEnabled() const override
    {
        return m_enabled;
    }
    void setVisible(bool) override
    {
    }
    QPlatformMenuItem *menuItemAt(int position) const override;
    QPlatformMenuItem *menuItemForTag(quintptr tag) const override;
    QPlatformMenuItem *createMenuItem() const override;
    QPlatformMenu *createSubMenu() const override;

    /// Exports the menu and asks the host for the pie, at `targetRect` in
    /// `parentWindow` (native pixels, as Qt Quick gives it). When the pie does
    /// not open, the menu closes again at once (aboutToHide), logged.
    void showPopup(const QWindow *parentWindow, const QRect &targetRect, const QPlatformMenuItem *item) override;
    void dismiss() override;

    QString text() const
    {
        return m_text;
    }
    const QList<PlatformMenuItem *> &items() const
    {
        return m_items;
    }

private:
    QList<PlatformMenuItem *> m_items;
    quintptr m_tag = 0;
    QString m_text;
    bool m_enabled = true;
    QPointer<QObject> m_export; ///< While shown: the DBusMenu object.
};

/// A PlatformMenu over DBusMenu (com.canonical.dbusmenu), the same shape as
/// MenuExport: root id 0, item ids given on first sight.
class PlatformMenuExport : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "com.canonical.dbusmenu")
    Q_PROPERTY(uint Version READ version)
    Q_PROPERTY(QString TextDirection READ textDirection)
    Q_PROPERTY(QString Status READ status)

public:
    /// `list`: as the themed classic list (classicListAsked(), rule 2.41).
    PlatformMenuExport(PlatformMenu *menu, const QRect &anchor, bool list, QObject *parent = nullptr);

    uint version() const
    {
        return 3;
    }
    QString textDirection() const;
    QString status() const
    {
        return QStringLiteral("normal");
    }

public Q_SLOTS:
    uint GetLayout(int parentId, int recursionDepth, const QStringList &propertyNames, ticktock::qtbridge::LayoutItem &layout);
    QList<ticktock::qtbridge::ItemProperties> GetGroupProperties(const QList<int> &ids, const QStringList &propertyNames);
    QDBusVariant GetProperty(int id, const QString &name);
    void Event(int id, const QString &eventId, const QDBusVariant &data, uint timestamp);
    bool AboutToShow(int id);

Q_SIGNALS:
    Q_SCRIPTABLE void LayoutUpdated(uint revision, int parent);

public:
    /// What the host did, for the PlatformMenu that exported this: plain
    /// callbacks, not signals, since D-Bus relays an exported object's
    /// signals and logged "Cannot relay signal … Pointers are not supported"
    /// at each choice (the kind of noise live walk LW-31 found).
    std::function<void(PlatformMenuItem *item)> onChosen;
    std::function<void()> onDismissed;
    void dismissed()
    {
        if (onDismissed) {
            onDismissed();
        }
    }

private:
    LayoutItem layoutOf(PlatformMenu *menu, int id, int depth);
    QVariantMap propertiesOf(PlatformMenuItem *item) const;
    int idFor(PlatformMenuItem *item);

    QPointer<PlatformMenu> m_menu;
    QRect m_anchor;
    bool m_list = false;
    QHash<int, QPointer<PlatformMenuItem>> m_items;
    QHash<PlatformMenuItem *, int> m_ids;
    int m_nextId = 1;
    uint m_revision = 1;
};

} // namespace ticktock::qtbridge

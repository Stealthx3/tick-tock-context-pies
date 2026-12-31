// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "platformmenu.h"
#include "keyboardback.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCall>
#include <QGuiApplication>
#include <QLoggingCategory>
#include <QPointer>
#include <QWindow>

using namespace Qt::StringLiterals;

Q_DECLARE_LOGGING_CATEGORY(lcBridge)

namespace ticktock::qtbridge
{

namespace
{
const QString hostService = u"org.ticktock.ContextPies"_s;
int exportCount = 0;
} // namespace

// ---- PlatformMenuItem -------------------------------------------------------

void PlatformMenuItem::setMenu(QPlatformMenu *menu)
{
    m_menu = menu;
}

PlatformMenu *PlatformMenuItem::menu() const
{
    return qobject_cast<PlatformMenu *>(m_menu.data());
}

// ---- PlatformMenu -----------------------------------------------------------

void PlatformMenu::insertMenuItem(QPlatformMenuItem *item, QPlatformMenuItem *before)
{
    auto *ours = qobject_cast<PlatformMenuItem *>(item);
    if (!ours) {
        return;
    }
    const qsizetype at = m_items.indexOf(qobject_cast<PlatformMenuItem *>(before));
    if (at < 0) {
        m_items.append(ours);
    } else {
        m_items.insert(at, ours);
    }
}

void PlatformMenu::removeMenuItem(QPlatformMenuItem *item)
{
    m_items.removeAll(qobject_cast<PlatformMenuItem *>(item));
}

QPlatformMenuItem *PlatformMenu::menuItemAt(int position) const
{
    return position >= 0 && position < m_items.size() ? m_items.at(position) : nullptr;
}

QPlatformMenuItem *PlatformMenu::menuItemForTag(quintptr tag) const
{
    for (PlatformMenuItem *item : m_items) {
        if (item->tag() == tag) {
            return item;
        }
    }
    return nullptr;
}

QPlatformMenuItem *PlatformMenu::createMenuItem() const
{
    return new PlatformMenuItem;
}

QPlatformMenu *PlatformMenu::createSubMenu() const
{
    return new PlatformMenu;
}

void PlatformMenu::showPopup(const QWindow *parentWindow, const QRect &targetRect, const QPlatformMenuItem *)
{
    if (m_export) {
        return; // already open as a pie
    }
    // Qt Quick gives the point in native pixels of the window; the anchor is
    // in its logical coordinates, as the host places it (rule 2.18).
    const qreal dpr = parentWindow ? parentWindow->devicePixelRatio() : 1.0;
    const QRect anchor(QPoint(qRound(targetRect.x() / dpr), qRound(targetRect.y() / dpr)), QSize(1, 1));
    auto *exported = new PlatformMenuExport(this, anchor, classicListAsked(), this);
    const QString path = u"/org/ticktock/qtbridge/quickmenu%1"_s.arg(++exportCount);
    QDBusConnection bus = QDBusConnection::sessionBus();
    bus.registerObject(path, exported, QDBusConnection::ExportAllSlots | QDBusConnection::ExportAllProperties | QDBusConnection::ExportScriptableSignals);
    m_export = exported;
    const auto finish = [this, exported, path] {
        if (exported->property("finished").toBool()) {
            return; // chosen, then closed by the app: once
        }
        exported->setProperty("finished", true);
        QDBusConnection::sessionBus().unregisterObject(path);
        exported->deleteLater();
        if (m_export == exported) {
            m_export.clear();
        }
        // Queued: Qt Quick closes the Menu from aboutToHide, which may call
        // dismiss() again.
        QMetaObject::invokeMethod(
            this,
            [this] {
                Q_EMIT aboutToHide();
            },
            Qt::QueuedConnection);
    };

    const QString app = QGuiApplication::desktopFileName().isEmpty() ? QCoreApplication::applicationName() : QGuiApplication::desktopFileName();
    QDBusMessage call = QDBusMessage::createMethodCall(hostService, u"/ContextPies"_s, hostService, u"ShowMenu"_s);
    call << bus.baseService() << path << app << (parentWindow ? parentWindow->title() : QString()) << u"qmenu"_s << -1 << -1;
    const QDBusMessage reply = bus.call(call, QDBus::BlockWithGui, 3000);
    const bool opened = reply.type() == QDBusMessage::ReplyMessage && !reply.arguments().isEmpty() && reply.arguments().first().toBool();
    qCInfo(lcBridge, "tick-tock Qt bridge: Qt Quick native menu %s", opened ? "opened as a pie" : "not opened: the pie did not open (no menu shows)");
    if (!opened) {
        finish();
        return;
    }
    Q_EMIT aboutToShow();
    exported->onChosen = [finish](PlatformMenuItem *item) {
        if (item) {
            Q_EMIT item->activated();
        }
        finish();
    };
    exported->onDismissed = finish;
}

void PlatformMenu::dismiss()
{
    if (!m_export) {
        return;
    }
    // The app closes the menu itself: close the pie too.
    QDBusConnection::sessionBus().asyncCall(QDBusMessage::createMethodCall(hostService, u"/ContextPies"_s, hostService, u"Dismiss"_s));
    static_cast<PlatformMenuExport *>(m_export.data())->dismissed();
}

// ---- PlatformMenuExport -----------------------------------------------------

PlatformMenuExport::PlatformMenuExport(PlatformMenu *menu, const QRect &anchor, bool list, QObject *parent)
    : QObject(parent)
    , m_menu(menu)
    , m_anchor(anchor)
    , m_list(list)
{
}

QString PlatformMenuExport::textDirection() const
{
    return QGuiApplication::layoutDirection() == Qt::RightToLeft ? u"rtl"_s : u"ltr"_s;
}

int PlatformMenuExport::idFor(PlatformMenuItem *item)
{
    const auto it = m_ids.constFind(item);
    if (it != m_ids.constEnd()) {
        return *it;
    }
    const int id = m_nextId++;
    m_ids.insert(item, id);
    m_items.insert(id, item);
    return id;
}

QVariantMap PlatformMenuExport::propertiesOf(PlatformMenuItem *item) const
{
    QVariantMap p;
    if (!item) {
        return p;
    }
    if (item->isSeparator()) {
        p[u"type"_s] = u"separator"_s;
        return p;
    }
    p[u"label"_s] = toDBusLabel(item->text());
    if (!item->icon().name().isEmpty()) {
        p[u"icon-name"_s] = item->icon().name();
    }
    if (!item->isEnabled()) {
        p[u"enabled"_s] = false;
    }
    if (!item->isVisible()) {
        p[u"visible"_s] = false;
    }
    if (item->isCheckable()) {
        p[u"toggle-type"_s] = u"checkmark"_s; // QPlatformMenuItem says nothing of groups
        p[u"toggle-state"_s] = item->isChecked() ? 1 : 0;
    }
    if (item->menu()) {
        p[u"children-display"_s] = u"submenu"_s;
    }
    return p;
}

LayoutItem PlatformMenuExport::layoutOf(PlatformMenu *menu, int id, int depth)
{
    LayoutItem layout;
    layout.id = id;
    if (id != 0) {
        layout.properties = propertiesOf(m_items.value(id));
    } else {
        layout.properties[u"children-display"_s] = u"submenu"_s;
        layout.properties[u"x-ticktock-anchor"_s] = u"%1,%2,%3,%4"_s.arg(m_anchor.x()).arg(m_anchor.y()).arg(m_anchor.width()).arg(m_anchor.height());
        if (m_list) {
            layout.properties[u"x-ticktock-form"_s] = u"list"_s;
        }
    }
    if (!menu || depth == 0) {
        return layout;
    }
    for (PlatformMenuItem *item : menu->items()) {
        layout.children << layoutOf(item->menu(), idFor(item), depth < 0 ? -1 : depth - 1);
    }
    return layout;
}

uint PlatformMenuExport::GetLayout(int parentId, int recursionDepth, const QStringList &, LayoutItem &layout)
{
    if (parentId == 0) {
        layout = layoutOf(m_menu, 0, recursionDepth);
    } else {
        PlatformMenuItem *item = m_items.value(parentId);
        layout = layoutOf(item ? item->menu() : nullptr, parentId, recursionDepth);
    }
    return m_revision;
}

QList<ItemProperties> PlatformMenuExport::GetGroupProperties(const QList<int> &ids, const QStringList &)
{
    QList<ItemProperties> out;
    for (const int id : ids) {
        if (PlatformMenuItem *item = m_items.value(id)) {
            out << ItemProperties{id, propertiesOf(item)};
        }
    }
    return out;
}

QDBusVariant PlatformMenuExport::GetProperty(int id, const QString &name)
{
    return QDBusVariant(propertiesOf(m_items.value(id)).value(name));
}

void PlatformMenuExport::Event(int id, const QString &eventId, const QDBusVariant &, uint)
{
    if (eventId == u"clicked"_s) {
        PlatformMenuItem *item = m_items.value(id);
        if (!item || !item->isEnabled() || item->menu()) {
            return;
        }
        // Once the app has the keyboard back from the pie (keyboardback.h).
        afterKeyboardBack(this, [this, item = QPointer<PlatformMenuItem>(item)] {
            if (item && item->isEnabled() && onChosen) {
                onChosen(item);
            }
        });
    } else if (eventId == u"closed"_s && id == 0) {
        dismissed();
    }
}

bool PlatformMenuExport::AboutToShow(int id)
{
    PlatformMenuItem *item = m_items.value(id);
    PlatformMenu *sub = item ? item->menu() : nullptr;
    if (!sub) {
        return false;
    }
    const auto before = sub->items();
    Q_EMIT sub->aboutToShow(); // late content (rule 2.23)
    if (sub->items() == before) {
        return false;
    }
    ++m_revision;
    Q_EMIT LayoutUpdated(m_revision, id);
    return true;
}

} // namespace ticktock::qtbridge

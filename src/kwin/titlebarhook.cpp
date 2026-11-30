// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// ticktock-titlebar: the one compiled KWin exception the standing rules allow
// (case study p. 44; maintainer decision of 2026-11-30): the title bar's
// context trigger opens the window pie instead of KWin's window menu (rules
// 2.40, 5.18). It patches nothing in KWin and runs no window actions; it only
// reports, over D-Bus to org.ticktock.WindowPie /WindowPie (interface
// org.ticktock.WindowPie, docs/window-pie.md):
//
//   ContextTrigger(window, input, x, y, state)
//       KWin's window menu was asked for: a title bar's right button (kwinrc's
//       binding stays "Operations menu"), the pen's barrel button, the window
//       operations shortcut, or a client-side title bar
//       (xdg_toplevel.show_window_menu). KWin's own menu is kept off screen
//       and closed. `input` is the device of the last input event: mouse,
//       touchpad, pen, touch or keyboard; `state` is what the window pie
//       model needs (WindowState).
//   TitleBarPress(window, input, x, y, id, state), TitleBarMove(id, x, y),
//   TitleBarRelease(id)
//       A touch or a pen tip pressed on a server-side title bar. KWin opens no
//       menu for these; the host applies the input matrix's press and hold
//       (rule 2.18), so the matrix decides, not this plugin.
//
// With nobody on org.ticktock.WindowPie, KWin's own menu opens as always, so
// a stopped shell never leaves a window without one.
//
// It also answers where the pointer is (org.kde.KWin /TickTock/Pointer,
// org.ticktock.KWinPointer.Position, "x,y"): apps on Wayland cannot know, and
// the context pie host opens the Qt bridge's menus there.

#include <core/inputdevice.h>
#include <core/output.h>
#include <input.h>
#include <input_event.h>
#include <input_event_spy.h>
#include <plugin.h>
#include <virtualdesktops.h>
#include <window.h>
#include <workspace.h>

#include "useractionsmenu.h"

#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QEvent>
#include <QMenu>
#include <QPointer>
#include <QTimer>

#include <map>

using namespace KWin;
using namespace Qt::StringLiterals;

namespace
{
const QString service = u"org.ticktock.WindowPie"_s;
const QString objectPath = u"/WindowPie"_s;
const QString interface = u"org.ticktock.WindowPie"_s;

bool hostPresent()
{
    QDBusConnectionInterface *bus = QDBusConnection::sessionBus().interface();
    return bus && bus->isServiceRegistered(service);
}

void call(const QString &method, const QVariantList &args)
{
    QDBusMessage m = QDBusMessage::createMethodCall(service, objectPath, interface, method);
    m.setArguments(args);
    QDBusConnection::sessionBus().asyncCall(m);
}

QString deviceKind(const InputDevice *device)
{
    if (!device) {
        return u"mouse"_s;
    }
    if (device->isTabletTool()) {
        return u"pen"_s;
    }
    if (device->isTouchpad()) {
        return u"touchpad"_s;
    }
    if (device->isKeyboard() && !device->isPointer()) {
        return u"keyboard"_s;
    }
    return u"mouse"_s;
}

/// A server-side title bar under `pos`, or null. PLACEHOLDER: the title bar
/// is the decoration above the client area (KDecoration does not export its
/// title bar's rectangle here).
Window *titleBarAt(const QPointF &pos)
{
    Window *w = input()->findToplevel(pos);
    if (!w || !w->isDecorated()) {
        return nullptr;
    }
    const RectF frame = w->frameGeometry();
    const RectF client = w->clientGeometry();
    return frame.contains(pos) && pos.y() < client.y() ? w : nullptr;
}

/// What the window pie model needs (WindowState in windowpie.h).
QVariantMap stateOf(Window *w)
{
    QVariantMap s{
        {u"title"_s, w->caption()},
        {u"app"_s, w->resourceClass()},
        {u"appId"_s, w->desktopFileName()},
        {u"maximized"_s, w->maximizeMode() == MaximizeFull},
        {u"canMaximize"_s, w->isMaximizable()},
        {u"keepOnTop"_s, w->keepAbove()},
        {u"canTile"_s, w->isResizable()},
        {u"canClose"_s, w->isCloseable()},
        {u"canMinimize"_s, w->isMinimizable()},
        {u"onAllDesktops"_s, w->isOnAllDesktops()},
    };
    QStringList desktops;
    for (VirtualDesktop *d : VirtualDesktopManager::self()->desktops()) {
        desktops << d->id() + u'\t' + d->name();
    }
    s[u"desktops"_s] = desktops;
    if (!w->desktops().isEmpty()) {
        s[u"currentDesktop"_s] = w->desktops().first()->id();
    }
    QStringList others;
    const QPointF center = w->frameGeometry().center();
    for (LogicalOutput *o : workspace()->outputs()) {
        if (!o->geometry().contains(center.toPoint())) {
            others << o->name();
        }
    }
    s[u"otherScreens"_s] = others;
    return s;
}

/// org.kde.KWin /TickTock/Pointer: where the pointer is, for the context pie
/// host, whose callers on Wayland cannot know (the Qt bridge's menus).
class PointerService : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.ticktock.KWinPointer")

public Q_SLOTS:
    QString Position() const
    {
        const QPointF p = input()->globalPointer();
        return QString::number(p.x()) + u',' + QString::number(p.y());
    }
};

class TitleBarHook : public Plugin, public InputEventSpy
{
public:
    TitleBarHook()
    {
        // The pointer position, which the context pie host also needs for the
        // Qt bridge's menus, is answered either way.
        QDBusConnection::sessionBus().registerObject(u"/TickTock/Pointer"_s, &m_pointer, QDBusConnection::ExportAllSlots);
        // A stopgap until KWin carries the windowMenuRequested scripting
        // signal (patches/kwin/0001): where it does, Tick-Tock's KWin script
        // takes the window menu, and this plugin stands down.
        if (workspace() && workspace()->metaObject()->indexOfSignal("windowMenuRequested(KWin::Window*,QPoint)") >= 0) {
            qInfo("ticktock-titlebar: KWin has windowMenuRequested; standing down");
            m_standDown = true;
            return;
        }
        input()->installInputEventSpy(this);
        qApp->installEventFilter(this);
    }
    ~TitleBarHook() override
    {
        QDBusConnection::sessionBus().unregisterObject(u"/TickTock/Pointer"_s);
        if (!m_standDown && input()) {
            input()->uninstallInputEventSpy(this);
        }
    }

    // ---- Which input asked (InputEventSpy) --------------------------------
    void pointerButton(PointerButtonEvent *event) override
    {
        m_lastInput = deviceKind(event->device);
    }
    void keyboardKey(KeyboardKeyEvent *) override
    {
        m_lastInput = u"keyboard"_s;
    }
    void tabletToolButtonEvent(TabletToolButtonEvent *) override
    {
        m_lastInput = u"pen"_s;
    }
    void tabletToolTipEvent(TabletToolTipEvent *event) override
    {
        m_lastInput = u"pen"_s;
        const quint32 id = penId;
        if (event->type == TabletToolTipEvent::Press) {
            press(id, u"pen"_s, event->position);
        } else {
            release(id);
        }
    }
    void tabletToolAxisEvent(TabletToolAxisEvent *event) override
    {
        move(penId, event->position);
    }
    void touchDown(TouchDownEvent *event) override
    {
        m_lastInput = u"touch"_s;
        press(quint32(event->id), u"touch"_s, event->pos);
    }
    void touchMotion(TouchMotionEvent *event) override
    {
        move(quint32(event->id), event->pos);
    }
    void touchUp(TouchUpEvent *event) override
    {
        release(quint32(event->id));
    }

protected:
    // ---- KWin's window menu (UserActionsMenu) ------------------------------
    bool eventFilter(QObject *watched, QEvent *event) override
    {
        // The window menu is a top-level QMenu that UserActionsMenu builds
        // the first time it is shown, and it is polished before it shows.
        // Follow every top-level QMenu KWin polishes; aboutToShow() then asks
        // UserActionsMenu whether the menu is for a window.
        if (event->type() == QEvent::Polish) {
            auto *menu = qobject_cast<QMenu *>(watched);
            if (menu && !menu->parentWidget()) {
                QObject::connect(menu, &QMenu::aboutToShow, this, [this, guard = QPointer<QMenu>(menu)] {
                    if (guard) {
                        aboutToShow(guard);
                    }
                }); // a widget is polished once
            }
        }
        return Plugin::eventFilter(watched, event);
    }

private:
    static constexpr quint32 penId = 0xffff0000u;

    void aboutToShow(QMenu *menu)
    {
        UserActionsMenu *actions = workspace()->userActionsMenu();
        Window *window = nullptr;
        for (Window *w : workspace()->windows()) {
            if (actions->isMenuWindow(w)) {
                window = w;
                break;
            }
        }
        if (!window) {
            return; // another menu (an application menu, for example)
        }
        const bool handOver = hostPresent();
        qInfo("ticktock-titlebar: window menu asked for (%s), %s", qPrintable(m_lastInput), handOver ? "handed to the window pie" : "KWin's own menu");
        menu->setAttribute(Qt::WA_DontShowOnScreen, handOver);
        if (!handOver) {
            return; // KWin's own menu, as always
        }
        // Where: the pointer for pointer-like inputs; for the keyboard, the
        // top left of the window as KWin's own menu does (PLACEHOLDER).
        QPointF at = input()->globalPointer();
        if (m_lastInput == u"keyboard"_s) {
            at = window->frameGeometry().topLeft() + QPointF(window->frameGeometry().width() / 2, 0);
        }
        call(u"ContextTrigger"_s, {window->internalId().toString(), m_lastInput, at.x(), at.y(), stateOf(window)});
        QTimer::singleShot(0, this, [] {
            if (UserActionsMenu *menu = workspace() ? workspace()->userActionsMenu() : nullptr) {
                menu->close();
            }
        });
    }

    // ---- Touch and pen on a title bar: raw presses for press and hold ------
    void press(quint32 id, const QString &kind, const QPointF &pos)
    {
        Window *w = titleBarAt(pos);
        if (!w || !hostPresent()) {
            return;
        }
        m_pressed[id] = true;
        call(u"TitleBarPress"_s, {w->internalId().toString(), kind, pos.x(), pos.y(), id, stateOf(w)});
    }
    void move(quint32 id, const QPointF &pos)
    {
        if (m_pressed.count(id)) {
            call(u"TitleBarMove"_s, {id, pos.x(), pos.y()});
        }
    }
    void release(quint32 id)
    {
        if (m_pressed.erase(id)) {
            call(u"TitleBarRelease"_s, {id});
        }
    }

    PointerService m_pointer;
    QString m_lastInput = u"mouse"_s;
    bool m_standDown = false;
    std::map<quint32, bool> m_pressed;
};

} // namespace

class KWIN_EXPORT TitleBarHookFactory : public PluginFactory
{
    Q_OBJECT
    Q_PLUGIN_METADATA(IID PluginFactory_iid FILE "metadata.json")
    Q_INTERFACES(KWin::PluginFactory)

public:
    std::unique_ptr<Plugin> create() const override
    {
        return std::make_unique<TitleBarHook>();
    }
};

#include "titlebarhook.moc"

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
//       model needs (WindowState), plus "form": "list" when Shift was held
//       on a mouse's right-click (rule 2.41, the themed classic list).
//   TitleBarPress(window, input, x, y, id, state) -> (ms, tolerance)
//       A touch pressed on a server-side title bar. KWin opens no menu for
//       it; the host answers with the input matrix's press and hold (rule
//       2.18), so the matrix decides, not this plugin. The pen's context
//       trigger is its barrel button, which reaches KWin's window menu as a
//       right button.
//   TitleBarHold(window, input, x, y, id, state), then TitleBarMove(id, x, y)
//       and TitleBarRelease(id, x, y) or TitleBarCancel(id, undo)
//       The touch was held: the pie opens, and the finger, still down, goes
//       on through it in one stroke (rule 2.17). The pie's surface cannot see
//       that finger, since a touch belongs to where it went down, and after
//       the same time KWin would move the window with it: so the plugin takes
//       the touch from KWin and passes it on. Whether it is a hold is judged
//       here, by the events' own times, which the bus does not carry.
//
// With nobody on org.ticktock.WindowPie, KWin's own menu opens as always, so
// a stopped shell never leaves a window without one.


#include <core/inputdevice.h>
#include <core/output.h>
#include <effect/effecthandler.h>
#include <input.h>
#include <input_event.h>
#include <input_event_spy.h>
#include <plugin.h>
#include <touch_input.h>
#include <virtualdesktops.h>
#include <window.h>
#include <workspace.h>

#include "touchhold.h"
#include "useractionsmenu.h"

#include <QApplication>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QElapsedTimer>
#include <QEvent>
#include <QMenu>
#include <QPointer>
#include <QStyleHints>
#include <QTimer>

#include <algorithm>
#include <memory>

using namespace KWin;
using namespace Qt::StringLiterals;
using ticktock::titlebar::TouchHold;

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
        {u"fullscreen"_s, w->isFullScreen()},
        {u"canFullscreen"_s, w->isFullScreenable()},
        {u"noBorder"_s, w->noBorder()},
        {u"canNoBorder"_s, w->userCanSetNoBorder()},
        {u"keepBelow"_s, w->keepBelow()},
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

/// A finger on a server-side title bar (TouchHold): a hold opens the window
/// pie, and the finger goes on through it. It stands just before KWin's own
/// move and resize, so the lock screen, KWin's effects (the overview) and its
/// three-finger gestures keep the touches they take.
class TitleBarTouch : public QObject, public InputEventFilter
{
public:
    TitleBarTouch()
        : InputEventFilter(InputFilterOrder::InteractiveMoveResize)
    {
        m_timer.setSingleShot(true);
        m_timer.setTimerType(Qt::PreciseTimer);
        QObject::connect(&m_timer, &QTimer::timeout, this, [this] {
            // Once more round the event loop: when KWin was busy, a lift or a
            // move from before the time was up may still be waiting to be read.
            QTimer::singleShot(0, this, [this, press = m_press] {
                if (press == m_press && settled() && m_touch.expired()) {
                    hold();
                }
            });
        });
        input()->installInputEventFilter(this);
    }

    bool touchDown(TouchDownEvent *event) override
    {
        if (input()->touch()->touchPointCount() > 1) {
            return follow(m_touch.another(), {});
        }
        follow(m_touch.cancel(), {}); // an earlier one's end went elsewhere
        m_timer.stop();
        ++m_press;
        Window *window = titleBarAt(event->pos);
        if (!window || !hostPresent()) {
            return false;
        }
        // A second press in the very same place, soon enough to be the second
        // of a double click: the one case settled() could not tell.
        m_second = window == m_window && window->interactiveMoveResizeAnchor() == event->pos && m_sincePress.isValid()
            && m_sincePress.elapsed() <= QGuiApplication::styleHints()->mouseDoubleClickInterval();
        m_window = window;
        m_settled = false;
        m_sincePress.start();
        m_touch.press(event->id, {event->pos.x(), event->pos.y()}, event->time, QApplication::startDragDistance());
        ask();
        return false; // KWin raises the window and may drag it, as always
    }
    bool touchMotion(TouchMotionEvent *event) override
    {
        settled();
        return follow(m_touch.motion(event->id, {event->pos.x(), event->pos.y()}, event->time), event->pos);
    }
    bool touchUp(TouchUpEvent *event) override
    {
        settled();
        const bool take = follow(m_touch.release(event->id, event->time), m_last);
        if (input()->touch()->touchPointCount() == 0) {
            m_touch.drop();
        }
        return take;
    }
    bool touchCancel() override
    {
        const bool taken = m_touch.taken();
        follow(m_touch.cancel(), {});
        if (taken) {
            // KWin's title bar waits for this finger's lift, which never
            // comes, and would ignore every touch until then.
            input()->touch()->setDecorationPressId(-1);
        }
        return false;
    }

private:
    /// Asks the host how long this input's hold is (the input matrix).
    void ask()
    {
        const TouchHold::Point at = m_touch.pressedAt();
        QDBusMessage m = QDBusMessage::createMethodCall(service, objectPath, interface, u"TitleBarPress"_s);
        m << m_window->internalId().toString() << u"touch"_s << at.x << at.y << uint(m_touch.id()) << stateOf(m_window);
        auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(m), this);
        QObject::connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, press = m_press](QDBusPendingCallWatcher *call) {
            const QDBusPendingReply<int, double> reply = *call;
            call->deleteLater();
            if (press != m_press || !settled()) {
                return;
            }
            const int ms = reply.isValid() ? reply.argumentAt<0>() : -1;
            m_touch.answer(ms, reply.isValid() ? reply.argumentAt<1>() : 0);
            if (ms >= 0) {
                m_timer.start(std::max<qint64>(0, ms - m_sincePress.elapsed()));
            }
        });
    }
    /// Once KWin has handled the press: whether it is one that can hold. A
    /// press that KWin does not take as the start of a drag is something else
    /// already: a title bar button's, the second of a double click, or a
    /// command set for the title bar. It stays that.
    bool settled()
    {
        if (!m_settled && !m_touch.taken()) {
            m_settled = true;
            const TouchHold::Point at = m_touch.pressedAt();
            if (!m_window || m_second || m_window->interactiveMoveResizeAnchor() != QPointF(at.x, at.y)) {
                m_touch.drop();
            }
        }
        return !m_window.isNull();
    }
    /// Does what TouchHold says; whether KWin must not see the event.
    bool follow(const TouchHold::Result &result, const QPointF &pos)
    {
        if (result.hold && !hold()) {
            return false;
        }
        const uint id = uint(m_touch.id());
        switch (result.step) {
        case TouchHold::Step::None:
            break;
        case TouchHold::Step::Move:
            m_last = pos;
            call(u"TitleBarMove"_s, {id, pos.x(), pos.y()});
            break;
        case TouchHold::Step::Release:
            call(u"TitleBarRelease"_s, {id, m_last.x(), m_last.y()});
            break;
        case TouchHold::Step::Cancel:
        case TouchHold::Step::Undo:
            call(u"TitleBarCancel"_s, {id, result.step == TouchHold::Step::Undo});
            break;
        }
        return result.take;
    }
    /// The press is a hold: the touch is the pie's from here on.
    bool hold()
    {
        m_timer.stop();
        // The window closed meanwhile, or an effect over the whole screen
        // (the overview) opened and has the touches.
        if (!m_window || (effects && effects->activeFullScreenEffect())) {
            m_touch.drop();
            return false;
        }
        // KWin begins to move a window whose title bar is held, after about
        // the same time: back to where it was, and no more of it.
        if (m_window->isInteractiveMove() || m_window->isInteractiveResize()) {
            m_window->cancelInteractiveMoveResize();
        }
        m_window->processDecorationButtonRelease(Qt::LeftButton);
        const TouchHold::Point at = m_touch.pressedAt();
        m_last = QPointF(at.x, at.y);
        qInfo("ticktock-titlebar: title bar held (touch), handed to the window pie");
        call(u"TitleBarHold"_s, {m_window->internalId().toString(), u"touch"_s, at.x, at.y, uint(m_touch.id()), stateOf(m_window)});
        return true;
    }

    TouchHold m_touch;
    QPointer<Window> m_window;
    QTimer m_timer; ///< The hold time.
    QElapsedTimer m_sincePress;
    QPointF m_last; ///< Where the held finger is.
    quint64 m_press = 0; ///< Which press it is, for answers that come late.
    bool m_settled = true;
    bool m_second = false; ///< It may be the second of a double click.
};

class TitleBarHook : public Plugin, public InputEventSpy
{
public:
    TitleBarHook()
    {
        // A stopgap until KWin carries the windowMenuRequested scripting
        // signal (patches/kwin/0001): where it does, Tick-Tock's KWin script
        // takes the window menu, and this plugin stands down.
        if (workspace() && workspace()->metaObject()->indexOfSignal("windowMenuRequested(KWin::Window*,QPoint)") >= 0) {
            qInfo("ticktock-titlebar: KWin has windowMenuRequested; standing down");
            m_standDown = true;
            return;
        }
        input()->installInputEventSpy(this);
        m_touch = std::make_unique<TitleBarTouch>();
        qApp->installEventFilter(this);
    }
    ~TitleBarHook() override
    {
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
    void tabletToolTipEvent(TabletToolTipEvent *) override
    {
        m_lastInput = u"pen"_s;
    }
    void touchDown(TouchDownEvent *) override
    {
        m_lastInput = u"touch"_s;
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
        QVariantMap state = stateOf(window);
        // Shift held on the right-click: the themed classic list (rule 2.41).
        if (m_lastInput == u"mouse"_s && (input()->keyboardModifiers() & Qt::ShiftModifier)) {
            state[u"form"_s] = u"list"_s;
        }
        call(u"ContextTrigger"_s, {window->internalId().toString(), m_lastInput, at.x(), at.y(), state});
        QTimer::singleShot(0, this, [] {
            if (UserActionsMenu *menu = workspace() ? workspace()->userActionsMenu() : nullptr) {
                menu->close();
            }
        });
    }

    QString m_lastInput = u"mouse"_s;
    bool m_standDown = false;
    std::unique_ptr<TitleBarTouch> m_touch;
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

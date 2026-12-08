// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "contextservice.h"
#include "menubridge.h"
#include <QTimer>
#include <QMenu>
#include <QMenuBar>
#include <QMainWindow>

#include <QApplication>
#include <QContextMenuEvent>
#include <QCoreApplication>
#include <QDBusConnection>
#include <QGuiApplication>
#include <QWidget>
#include <QWindow>

using namespace Qt::StringLiterals;

namespace ticktock::qtbridge
{

ContextService::ContextService(QObject *parent)
    : QObject(parent)
{
}

void ContextService::registerLater()
{
    QMetaObject::invokeMethod(
        this,
        [this] {
            QDBusConnection bus = QDBusConnection::sessionBus();
            if (bus.isConnected() && bus.registerObject(u"/QtBridge"_s, this, QDBusConnection::ExportAllSlots)) {
                bus.registerService(u"org.ticktock.QtBridge.pid%1"_s.arg(QCoreApplication::applicationPid()));
            }
        },
        Qt::QueuedConnection);
}

bool ContextService::ShowContextMenu(const QString &caption, int x, int y, const QString &input)
{
    QWindow *target = nullptr;
    const QWindowList windows = QGuiApplication::topLevelWindows();
    for (QWindow *w : windows) {
        if (w->isVisible() && !caption.isEmpty() && w->title() == caption) {
            target = w;
            break;
        }
    }
    if (!target) {
        target = QGuiApplication::focusWindow();
    }
    if (!target) {
        for (QWindow *w : windows) {
            if (w->isVisible() && (w->type() == Qt::Window || w->type() == Qt::Dialog)) {
                target = w;
                break;
            }
        }
    }
    if (!target) {
        return false;
    }
    const bool keyboard = input == u"keyboard"_s;
    const QPoint local(x, y);
    // Qt Widgets take a pointer's context menu event only at a widget (their
    // window makes its own from the mouse press): the widget under the
    // point, from which Qt passes it on to its parents until one takes it.
    if (!keyboard && qobject_cast<QApplication *>(QCoreApplication::instance())) {
        const QWidgetList tops = QApplication::topLevelWidgets();
        for (QWidget *top : tops) {
            if (top->windowHandle() == target) {
                QWidget *at = top->childAt(local);
                if (!at) {
                    at = top;
                }
                QCoreApplication::postEvent(at, new QContextMenuEvent(QContextMenuEvent::Mouse, at->mapFrom(top, local), target->mapToGlobal(local),
                                                                      QGuiApplication::keyboardModifiers()));
                return true;
            }
        }
    }
    QCoreApplication::postEvent(target,
                                new QContextMenuEvent(keyboard ? QContextMenuEvent::Keyboard : QContextMenuEvent::Mouse, local, target->mapToGlobal(local),
                                                      QGuiApplication::keyboardModifiers()));
    return true;
}

QString ContextService::ExportMenuBar(const QString &caption)
{
    auto *app = qobject_cast<QApplication *>(QCoreApplication::instance());
    if (!app) {
        return {};
    }
    QWidget *window = nullptr;
    const QWidgetList tops = QApplication::topLevelWidgets();
    for (QWidget *w : tops) {
        if (w->isVisible() && !caption.isEmpty() && w->windowTitle() == caption) {
            window = w;
            break;
        }
    }
    if (!window) {
        window = QApplication::activeWindow();
    }
    if (!window) {
        for (QWidget *w : tops) {
            if (w->isVisible() && qobject_cast<QMainWindow *>(w)) {
                window = w;
                break;
            }
        }
    }
    QMenuBar *bar = nullptr;
    if (auto *main = qobject_cast<QMainWindow *>(window)) {
        bar = main->menuWidget() ? qobject_cast<QMenuBar *>(main->menuWidget()) : nullptr;
    }
    if (!bar && window) {
        bar = window->findChild<QMenuBar *>();
    }
    if (!bar || bar->actions().isEmpty()) {
        return {};
    }
    // The bar's menus in one menu (the same QActions), exported as the
    // bridge exports a context menu: choosing triggers the action.
    auto *menu = new QMenu;
    menu->addActions(bar->actions());
    auto *exported = new MenuExport(menu, this);
    const QString path = u"/org/ticktock/qtbridge/menubar%1"_s.arg(++m_menuBars);
    QDBusConnection::sessionBus().registerObject(path, exported, QDBusConnection::ExportAllSlots | QDBusConnection::ExportScriptableSignals);
    const auto finish = [exported, menu, path] {
        QDBusConnection::sessionBus().unregisterObject(path);
        exported->deleteLater();
        menu->deleteLater();
    };
    connect(exported, &MenuExport::chosen, exported, [finish](QAction *action) {
        action->trigger();
        finish();
    });
    connect(exported, &MenuExport::dismissed, exported, finish);
    QTimer::singleShot(60000, exported, finish);
    return path;
}

} // namespace ticktock::qtbridge

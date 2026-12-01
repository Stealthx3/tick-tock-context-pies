// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "contextservice.h"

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

} // namespace ticktock::qtbridge

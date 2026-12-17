// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The app a menu entry starts, so its slice shows that app's icon: the app's
// own Icon=, and the theme's icon for the app where it has one (menu format
// `appId`). Some launchers borrow a name other things use ("printer"), share
// one with another app, or have none, so the icon name cannot tell; the
// desktop file id can. Header only: the host's QMenu reader and the Qt bridge
// (in the app's process) both use it.

#pragma once

#include <KService>
#include <KServiceAction>

#include <QAction>
#include <QStandardPaths>
#include <QString>
#include <QUrl>
#include <QVariant>

namespace ticktock::contextpies
{

/// An app's desktop file id, without ".desktop" ("org.kde.kate").
inline QString desktopIdOf(const KService::Ptr &service)
{
    if (!service) {
        return {};
    }
    QString id = service->menuId();
    if (id.isEmpty()) {
        id = service->storageId();
        if (id.contains(QLatin1Char('/'))) { // not in the menu: its file's name
            id = id.mid(id.lastIndexOf(QLatin1Char('/')) + 1);
        }
    }
    if (id.endsWith(QLatin1String(".desktop"))) {
        id.chop(8);
    }
    return id;
}

/// An installed app by a desktop file id (".desktop" optional) or a desktop
/// file's path; null when there is none or it is no app (a service menu).
inline KService::Ptr appByDesktopFile(const QString &idOrPath)
{
    if (idOrPath.isEmpty()) {
        return {};
    }
    KService::Ptr s;
    if (idOrPath.startsWith(QLatin1Char('/'))) {
        s = KService::serviceByDesktopPath(idOrPath);
        if (!s && idOrPath.endsWith(QLatin1String(".desktop"))) {
            s = KService::Ptr(new KService(idOrPath));
            if (!s->isValid()) {
                s.reset();
            }
        }
    } else {
        const QString id = idOrPath.endsWith(QLatin1String(".desktop")) ? idOrPath : idOrPath + QLatin1String(".desktop");
        s = KService::serviceByMenuId(id);
        if (!s) {
            s = KService::serviceByStorageId(id);
        }
        if (!s) {
            s = KService::serviceByDesktopName(id.chopped(8));
        }
        if (!s) {
            // Not in the menu (no applications.menu, as in a bare container):
            // the file itself, where the desktop file id says it is.
            const QString file = QStandardPaths::locate(QStandardPaths::GenericDataLocation, QLatin1String("applications/") + id);
            if (!file.isEmpty()) {
                s = KService::Ptr(new KService(file));
                if (!s->isValid()) {
                    s.reset();
                }
            }
        }
    }
    return s && s->isApplication() ? s : KService::Ptr();
}

/// The app whose icon an entry shows because choosing it starts that app, as
/// the action's data says:
/// - the app's KService (KIO's "Open with <app>" sets it);
/// - a desktop file, as its id or path, a string or a file: URL;
/// - one of an app's own desktop actions (KServiceAction) that has no icon
///   of its own; one with an icon keeps it, so the app's is not given.
/// Service menus and anything else: null.
inline KService::Ptr appOfAction(const QAction *action)
{
    if (!action) {
        return {};
    }
    const QVariant data = action->data();
    if (!data.isValid()) {
        return {};
    }
    if (data.metaType() == QMetaType::fromType<KService::Ptr>()) {
        const KService::Ptr s = data.value<KService::Ptr>();
        return s && s->isApplication() ? s : KService::Ptr();
    }
    if (data.metaType() == QMetaType::fromType<KServiceAction>()) {
        const KServiceAction a = data.value<KServiceAction>();
        const KService::Ptr s = a.service();
        return s && s->isApplication() && a.icon().isEmpty() && action->icon().isNull() ? s : KService::Ptr();
    }
    QString text;
    if (data.metaType() == QMetaType::fromType<QUrl>()) {
        const QUrl url = data.toUrl();
        text = url.isLocalFile() ? url.toLocalFile() : QString();
    } else if (data.metaType() == QMetaType::fromType<QString>()) {
        text = data.toString();
    }
    if (!text.endsWith(QLatin1String(".desktop"))) {
        return {};
    }
    return appByDesktopFile(text);
}

} // namespace ticktock::contextpies

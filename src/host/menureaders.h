// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// Readers: the menus apps publish, read into the core's SourceMenu
// (contextmenu.h) for translation into a pie. Host layer.
//
// - DBusMenu (com.canonical.dbusmenu): tray apps (a StatusNotifierItem's
//   Menu), global menus, and the Qt platform theme bridge (docs/status.md).
//   Written against the protocol: libdbusmenuqt is built into
//   plasma-workspace and not installed for others.
// - QMenu: KFileItemActions fills one; the Qt bridge reads apps' own.
// - KFileItemActions: a file's Open with… and service menu actions.

#pragma once

#include <contextmenu.h>

#include <QList>
#include <QPointer>
#include <QString>
#include <QUrl>
#include <QVariantMap>

#include <functional>
#include <memory>
#include <optional>

class QAction;
class QDBusArgument;
class QMenu;
class KFileItemActions;

namespace ticktock::contextpies
{

class SlotMemory;

/// The slot memory file (rule 2.30) shared by every process that opens context
/// pies (this host, The Timepiece's tray fans): takes a lock file next to it
/// (QLockFile), reads it, lets `update` change it, and saves it atomically
/// (QSaveFile). Returns false, and calls nothing, when the lock is not had
/// within `timeoutMs`. Use it for every read-modify-write of the file.
bool updateSlotMemory(const QString &path, const std::function<void(SlotMemory &)> &update, int timeoutMs = 2000);

/// One node of a DBusMenu layout, as GetLayout sends it: (ia{sv}av).
struct DBusMenuNode {
    int id = 0;
    QVariantMap properties;
    QList<DBusMenuNode> children;
};

/// Reads GetLayout's structure.
DBusMenuNode readDBusMenuLayout(const QDBusArgument &argument);

/// A DBusMenu layout as a source menu. Labels lose their '_' mnemonic,
/// shortcuts become Qt's text ("Ctrl+Q"), and every item's ref is its DBusMenu
/// id, which the click goes back with. DBusMenu has no item names, so ids come
/// from labels (docs/translation.md). Each leaf's action is "dbusmenu.event"
/// with args service and path. It carries the person's words for Quit
/// (quitwords.h) and, when an entry such as "Exit Foo" needs them to be told,
/// the names of the program that owns the service.
SourceMenu dbusMenuSource(const DBusMenuNode &root, const QString &service, const QString &path);

/// Fetches a DBusMenu: AboutToShow, then the whole layout; submenus that fill
/// in late (children-display "submenu" with no children) are asked once more.
/// Nothing when the app has no menu or does not answer in time.
std::optional<DBusMenuNode> fetchDBusMenu(const QString &service, const QString &path, int timeoutMs = 500);

/// Tells the app its item was chosen ("clicked").
void sendDBusMenuClicked(const QString &service, const QString &path, int id);

/// A StatusNotifierItem's Id, Title, Status and Menu path, read over D-Bus.
struct TrayItem {
    QString id;
    QString title;
    QString status;
    QString menuPath;
};
std::optional<TrayItem> readTrayItem(const QString &service, const QString &path, int timeoutMs = 500);

/// A QMenu as a source menu. Names are the actions' objectNames (KXMLGUI
/// action names); labels lose their '&'; QAction::priority gives the
/// priority, the menu's default action the default role, an exclusive
/// action group radio options. Every item's ref is its index path ("2/0").
/// Each leaf's action is "qmenu.trigger". Submenus get aboutToShow first, so
/// late content is read (rule 2.23).
SourceMenu qmenuSource(QMenu *menu);

/// The action at a ref from qmenuSource(), or null.
QAction *qmenuAction(QMenu *menu, const QString &ref);

/// The files a caller named (ShowFileActions): each string as a URL or a
/// path (QUrl::fromUserInput), without the empty and the invalid ones. An
/// empty list means there is nothing to open a file pie on.
QList<QUrl> fileTargetUrls(const QStringList &urls);

/// A file's actions from KFileItemActions: Open with… (the preferred app as
/// the default action) and the service menus, in a QMenu that lives as long
/// as this object. `targetKind` is the first file's MIME type. With no valid
/// URL the menu stays empty (KFileItemActions crashes on an empty list).
class FileActions
{
public:
    explicit FileActions(const QList<QUrl> &urls);
    ~FileActions();

    QMenu *menu() const;
    QString title() const; ///< The file's name, or "N files" (PLACEHOLDER wording).
    QString description() const; ///< The MIME type's comment.
    QString targetKind() const;
    bool isFolder() const; ///< One folder.
    bool canWrite() const; ///< Every file can be renamed, moved and removed.
    QList<QUrl> urls() const;

private:
    std::unique_ptr<QMenu> m_menu;
    KFileItemActions *m_actions = nullptr;
    QString m_title, m_description, m_kind;
    QList<QUrl> m_urls;
    bool m_folder = false;
    bool m_writable = true;
};

} // namespace ticktock::contextpies

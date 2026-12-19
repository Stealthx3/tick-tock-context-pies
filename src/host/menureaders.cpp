// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// readDBusMenuLayout() follows tick-tock-timepiece's src/host/dbusmenu.cpp.

#include "menureaders.h"
#include "appofaction.h"
#include "quitwords.h"

#include <quitentry.h>

#include <algorithm>

#include <QAction>
#include <QActionGroup>
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QDBusPendingCall>
#include <QDBusVariant>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QLockFile>
#include <QSaveFile>
#include <QMenu>
#include <QMimeDatabase>

#include <functional>

#include <slotmemory.h>

#include <KFileItem>
#include <KFileItemActions>
#include <KFileItemListProperties>

using namespace Qt::StringLiterals;

namespace ticktock::contextpies
{

namespace
{
const QString menuInterface = u"com.canonical.dbusmenu"_s;

std::string s(const QString &q)
{
    return q.toStdString();
}

/// Qt's own text menus (QLineEdit, QTextEdit) write the shortcut into the
/// action's text after a tab ("Copy\tCtrl+C"): the label is what comes
/// before it, and the rest is the shortcut when the item has none of its own.
void splitShortcut(SourceItem &item)
{
    const auto tab = item.label.find('\t');
    if (tab == std::string::npos) {
        return;
    }
    if (item.shortcut.empty()) {
        item.shortcut = item.label.substr(tab + 1);
    }
    item.label.erase(tab);
}

/// An entry that starts an app shows that app's icon: its own Icon=, and the
/// look the theme's for the app by its id (appofaction.h).
void giveApp(SourceItem &item, const QString &id, const KService::Ptr &app)
{
    item.app = s(id.endsWith(u".desktop"_s) ? id.chopped(8) : id);
    if (app && !app->icon().isEmpty()) {
        item.icon = s(app->icon());
    }
}

/// DBusMenu's shortcut property (aas): the first combination, as Qt writes it.
QString shortcutOf(const QVariant &v)
{
    QList<QStringList> combos;
    if (v.canConvert<QDBusArgument>()) {
        const QDBusArgument arg = v.value<QDBusArgument>();
        arg.beginArray();
        while (!arg.atEnd()) {
            QStringList keys;
            arg >> keys;
            combos << keys;
        }
        arg.endArray();
    }
    if (combos.isEmpty()) {
        return {};
    }
    QStringList out;
    for (const QString &k : std::as_const(combos.first())) {
        out << (k == u"Control"_s ? u"Ctrl"_s : k == u"Super"_s ? u"Meta"_s : k);
    }
    return out.join(u'+');
}

SourceItem dbusItem(const DBusMenuNode &node)
{
    const QVariantMap &p = node.properties;
    SourceItem item;
    const QString type = p.value(u"type"_s).toString();
    const QString label = QString::fromStdString(stripMnemonic(s(p.value(u"label"_s).toString()), '_'));
    if (type == u"separator"_s) {
        item.kind = label.isEmpty() ? SourceItem::Kind::Separator : SourceItem::Kind::Section;
        item.label = s(label);
        return item;
    }
    item.label = s(label);
    // Tick-Tock's own extension: the item's stable name, from the Qt bridge
    // (a QAction's objectName); other exporters do not send it.
    item.name = s(p.value(u"x-ticktock-name"_s).toString());
    item.icon = s(p.value(u"icon-name"_s).toString());
    // Tick-Tock's own extension too: the app the item starts (the Qt bridge,
    // appOfAction()), so its slice shows that app's icon.
    if (const QString app = p.value(u"x-ticktock-app"_s).toString(); !app.isEmpty()) {
        giveApp(item, app, appByDesktopFile(app));
    }
    item.enabled = p.value(u"enabled"_s, true).toBool();
    item.visible = p.value(u"visible"_s, true).toBool();
    item.shortcut = s(shortcutOf(p.value(u"shortcut"_s)));
    splitShortcut(item);
    const QString toggle = p.value(u"toggle-type"_s).toString();
    item.toggle = toggle == u"checkmark"_s ? Toggle::Check : toggle == u"radio"_s ? Toggle::Radio : Toggle::None;
    item.checked = p.value(u"toggle-state"_s).toInt() == 1;
    item.ref = std::to_string(node.id);
    item.submenu = p.value(u"children-display"_s).toString() == u"submenu"_s;
    for (const DBusMenuNode &child : node.children) {
        item.children.push_back(dbusItem(child));
    }
    return item;
}

QDBusMessage callMenu(const QString &service, const QString &path, const QString &method, const QVariantList &args, int timeoutMs)
{
    QDBusMessage m = QDBusMessage::createMethodCall(service, path, menuInterface, method);
    m.setArguments(args);
    return QDBusConnection::sessionBus().call(m, QDBus::Block, timeoutMs);
}

void lateSubmenus(const DBusMenuNode &node, QList<int> &ids)
{
    for (const DBusMenuNode &c : node.children) {
        if (c.children.isEmpty() && c.properties.value(u"children-display"_s).toString() == u"submenu"_s) {
            ids << c.id;
        }
        lateSubmenus(c, ids);
    }
}

std::optional<DBusMenuNode> layout(const QString &service, const QString &path, int timeoutMs)
{
    const QDBusMessage reply = callMenu(service, path, u"GetLayout"_s, {0, -1, QStringList()}, timeoutMs);
    if (reply.type() != QDBusMessage::ReplyMessage || reply.arguments().size() < 2) {
        return std::nullopt;
    }
    return readDBusMenuLayout(reply.arguments().at(1).value<QDBusArgument>());
}

/// The program that owns a bus name: its file's name and its process name.
/// Tray items often have an Id and Title that say nothing of the app. Asks
/// the bus itself, never the app.
std::vector<std::string> programNames(const QString &service)
{
    const QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.isConnected() || service.isEmpty()) {
        return {};
    }
    const QDBusReply<uint> pid = bus.interface()->servicePid(service);
    if (!pid.isValid() || pid.value() == 0) {
        return {};
    }
    const QString proc = u"/proc/%1/"_s.arg(pid.value());
    std::vector<std::string> names;
    QString program = QFile::symLinkTarget(proc + u"exe"_s);
    if (program.endsWith(u" (deleted)"_s)) {
        program.chop(10); // updated while it runs
    }
    if (const QString name = QFileInfo(program).fileName(); !name.isEmpty()) {
        names.push_back(s(name));
    }
    if (QFile comm(proc + u"comm"_s); comm.open(QIODevice::ReadOnly)) {
        names.push_back(comm.readAll().trimmed().toStdString());
    }
    return names;
}

SourceItem qmenuItem(QAction *a, const QString &ref, QMenu *menu)
{
    SourceItem item;
    const std::string label = stripMnemonic(s(a->text()), '&');
    if (a->isSeparator()) {
        item.kind = label.empty() ? SourceItem::Kind::Separator : SourceItem::Kind::Section;
        item.label = label;
        return item;
    }
    item.name = s(a->objectName());
    item.label = label;
    item.icon = s(a->icon().name());
    if (const KService::Ptr app = appOfAction(a)) {
        giveApp(item, desktopIdOf(app), app);
    }
    item.description = s(a->toolTip() != a->text() && a->toolTip() != QString::fromStdString(label) ? a->toolTip() : QString());
    item.shortcut = s(a->shortcut().toString(QKeySequence::PortableText));
    splitShortcut(item);
    item.enabled = a->isEnabled();
    item.visible = a->isVisible();
    if (a->isCheckable()) {
        const QActionGroup *g = a->actionGroup();
        item.toggle = g && g->exclusionPolicy() != QActionGroup::ExclusionPolicy::None ? Toggle::Radio : Toggle::Check;
        item.checked = a->isChecked();
    }
    item.priority = a->priority() == QAction::HighPriority ? Priority::High : a->priority() == QAction::LowPriority ? Priority::Low : Priority::Normal;
    if (menu->defaultAction() == a) {
        item.role = Role::Default;
    }
    item.ref = s(ref);
    if (QMenu *sub = a->menu()) {
        item.submenu = true;
        Q_EMIT sub->aboutToShow(); // late content (rule 2.23)
        const auto actions = sub->actions();
        for (int i = 0; i < actions.size(); ++i) {
            item.children.push_back(qmenuItem(actions.at(i), ref + u'/' + QString::number(i), sub));
        }
    }
    return item;
}
} // namespace

bool updateSlotMemory(const QString &path, const std::function<void(SlotMemory &)> &update, int timeoutMs)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QLockFile lock(path + u".lock"_s);
    lock.setStaleLockTime(10000); // a crashed writer's lock is old after 10 s
    if (!lock.tryLock(timeoutMs)) {
        return false;
    }
    SlotMemory memory;
    QFile in(path);
    if (in.open(QIODevice::ReadOnly)) {
        memory.load(in.readAll().toStdString()); // an unreadable file starts empty
        in.close();
    }
    update(memory);
    QSaveFile out(path);
    if (!out.open(QIODevice::WriteOnly)) {
        return false;
    }
    out.write(QByteArray::fromStdString(memory.save()));
    return out.commit();
}

DBusMenuNode readDBusMenuLayout(const QDBusArgument &argument)
{
    DBusMenuNode node;
    argument.beginStructure();
    argument >> node.id >> node.properties;
    argument.beginArray();
    while (!argument.atEnd()) {
        QDBusVariant child;
        argument >> child;
        const QVariant v = child.variant();
        if (v.canConvert<QDBusArgument>()) {
            node.children << readDBusMenuLayout(v.value<QDBusArgument>());
        }
    }
    argument.endArray();
    argument.endStructure();
    return node;
}

SourceMenu dbusMenuSource(const DBusMenuNode &root, const QString &service, const QString &path)
{
    SourceMenu m;
    m.actionType = "dbusmenu.event";
    m.actionArgs = {{"service", s(service)}, {"path", s(path)}};
    for (const QString &name : root.properties.value(u"x-ticktock-selection"_s).toStringList()) {
        m.selection.push_back(s(name));
    }
    m.selectionCount = std::size_t(std::max(0, root.properties.value(u"x-ticktock-selection-count"_s).toInt()));
    m.link = s(root.properties.value(u"x-ticktock-link"_s).toString());
    for (const DBusMenuNode &child : root.children) {
        m.items.push_back(dbusItem(child));
    }
    m.quitWords = quitWords();
    m.eraseWords = eraseWords();
    if (quitNeedsAppName(m.items, m.quitWords)) {
        m.appNames = programNames(service);
    }
    return m;
}

std::optional<DBusMenuNode> fetchDBusMenu(const QString &service, const QString &path, int timeoutMs)
{
    if (service.isEmpty() || path.isEmpty() || path == u"/"_s) {
        return std::nullopt;
    }
    callMenu(service, path, u"AboutToShow"_s, {0}, timeoutMs);
    auto root = layout(service, path, timeoutMs);
    if (!root) {
        return std::nullopt;
    }
    QList<int> late;
    lateSubmenus(*root, late);
    if (!late.isEmpty()) {
        bool update = false;
        for (const int id : std::as_const(late)) {
            const QDBusMessage r = callMenu(service, path, u"AboutToShow"_s, {id}, timeoutMs);
            update = update || (r.type() == QDBusMessage::ReplyMessage && !r.arguments().isEmpty() && r.arguments().first().toBool());
        }
        if (update) {
            if (auto again = layout(service, path, timeoutMs)) {
                root = again;
            }
        }
    }
    return root;
}

void sendDBusMenuClicked(const QString &service, const QString &path, int id)
{
    QDBusMessage event = QDBusMessage::createMethodCall(service, path, menuInterface, u"Event"_s);
    event << id << u"clicked"_s << QVariant::fromValue(QDBusVariant(0)) << uint(QDateTime::currentSecsSinceEpoch());
    QDBusConnection::sessionBus().asyncCall(event);
}

std::optional<TrayItem> readTrayItem(const QString &service, const QString &path, int timeoutMs)
{
    QDBusMessage get = QDBusMessage::createMethodCall(service, path, u"org.freedesktop.DBus.Properties"_s, u"GetAll"_s);
    get << u"org.kde.StatusNotifierItem"_s;
    const QDBusMessage reply = QDBusConnection::sessionBus().call(get, QDBus::Block, timeoutMs);
    if (reply.type() != QDBusMessage::ReplyMessage || reply.arguments().isEmpty()) {
        return std::nullopt;
    }
    QVariantMap props;
    reply.arguments().first().value<QDBusArgument>() >> props;
    TrayItem t;
    t.id = props.value(u"Id"_s).toString();
    t.title = props.value(u"Title"_s).toString();
    t.status = props.value(u"Status"_s).toString();
    t.menuPath = props.value(u"Menu"_s).value<QDBusObjectPath>().path();
    return t;
}

SourceMenu qmenuSource(QMenu *menu)
{
    SourceMenu m;
    m.title = s(menu->title());
    m.actionType = "qmenu.trigger";
    Q_EMIT menu->aboutToShow();
    const auto actions = menu->actions();
    for (int i = 0; i < actions.size(); ++i) {
        m.items.push_back(qmenuItem(actions.at(i), QString::number(i), menu));
    }
    return m;
}

QAction *qmenuAction(QMenu *menu, const QString &ref)
{
    QAction *a = nullptr;
    for (const QString &part : ref.split(u'/')) {
        bool ok = false;
        const int i = part.toInt(&ok);
        if (!menu || !ok || i < 0 || i >= menu->actions().size()) {
            return nullptr;
        }
        a = menu->actions().at(i);
        menu = a->menu();
    }
    return a;
}

QList<QUrl> fileTargetUrls(const QStringList &urls)
{
    QList<QUrl> out;
    for (const QString &u : urls) {
        if (u.trimmed().isEmpty()) {
            continue;
        }
        const QUrl url = QUrl::fromUserInput(u.trimmed());
        if (url.isValid() && !url.isEmpty()) {
            out << url;
        }
    }
    return out;
}

FileActions::FileActions(const QList<QUrl> &urls)
    : m_menu(std::make_unique<QMenu>())
{
    KFileItemList items;
    for (const QUrl &url : urls) {
        if (!url.isValid() || url.isEmpty()) {
            continue;
        }
        KFileItem item(url);
        item.determineMimeType();
        items << item;
    }
    for (const KFileItem &i : std::as_const(items)) {
        m_urls << i.url();
    }
    for (const KFileItem &i : std::as_const(items)) {
        // Writable when its folder is: renaming, moving and removing it.
        const QFileInfo dir(QFileInfo(i.localPath()).absolutePath());
        m_writable = m_writable && (i.localPath().isEmpty() || dir.isWritable());
    }
    m_folder = items.size() == 1 && items.first().isDir();
    if (!items.isEmpty()) {
        m_kind = items.first().mimetype();
        m_description = items.first().mimeComment();
        m_title = items.size() == 1 ? items.first().name() : u"%1 files"_s.arg(items.size());
    }
    if (items.isEmpty()) {
        return; // nothing to read: KFileItemActions crashes on an empty list (audit F-01)
    }
    m_actions = new KFileItemActions(m_menu.get());
    m_actions->setItemListProperties(KFileItemListProperties(items));
    m_actions->insertOpenWithActionsTo(nullptr, m_menu.get(), QStringList());
    // The preferred app's "Open with …" comes first: the default action, at
    // the top (rule 2.31). INTERPRETATION: KFileItemActions marks no default.
    const auto first = m_menu->actions();
    if (!first.isEmpty() && !first.first()->menu() && !first.first()->isSeparator()) {
        m_menu->setDefaultAction(first.first());
    }
    m_actions->addActionsTo(m_menu.get());
    // KIO names every service menu action "menuaction": a name that says
    // nothing would make their ids depend on their order, so their labels
    // are the keys instead (docs/translation.md, Ids).
    const std::function<void(QMenu *)> unname = [&](QMenu *menu) {
        for (QAction *a : menu->actions()) {
            if (a->objectName() == u"menuaction"_s) {
                a->setObjectName(QString());
            }
            if (a->menu()) {
                unname(a->menu());
            }
        }
    };
    unname(m_menu.get());
}

FileActions::~FileActions() = default;

QMenu *FileActions::menu() const
{
    return m_menu.get();
}

QString FileActions::title() const
{
    return m_title;
}

QString FileActions::description() const
{
    return m_description;
}

QString FileActions::targetKind() const
{
    return m_kind;
}

bool FileActions::isFolder() const
{
    return m_folder;
}

bool FileActions::canWrite() const
{
    return m_writable;
}

QList<QUrl> FileActions::urls() const
{
    return m_urls;
}

} // namespace ticktock::contextpies

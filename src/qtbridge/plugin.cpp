// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The Tick-Tock Qt platform theme (PROTOTYPE): QT_QPA_PLATFORMTHEME=ticktock.
// An app loads one platform theme, and Plasma apps load "kde"
// (plasma-integration), so this theme is a proxy: it loads the base theme
// (TICKTOCK_QPA_BASE_THEME, default "kde") through QPlatformThemeFactory,
// forwards every call to it, and adds only the menu bridge (menubridge.h).
// Uses Qt's private Gui API, as plasma-integration does, so it is built per
// Qt version.

#include "menubridge.h"
#include "platformmenu.h"

#include <QApplication>
#include <QFileInfo>
#include <QIcon>
#include <QKeySequence>
#include <QPixmap>
#include <QVariant>
#include <qpa/qplatformtheme.h>
#include <qpa/qplatformthemefactory_p.h>
#include <qpa/qplatformthemeplugin.h>

#include <QLoggingCategory>

#include <memory>

Q_LOGGING_CATEGORY(lcBridge, "ticktock.qtbridge", QtWarningMsg)

using namespace Qt::StringLiterals;

namespace
{
class ProxyTheme : public QPlatformTheme
{
public:
    ProxyTheme()
    {
        const QString name = qEnvironmentVariableIsSet("TICKTOCK_QPA_BASE_THEME") ? qEnvironmentVariable("TICKTOCK_QPA_BASE_THEME") : u"kde"_s;
        if (name != u"ticktock"_s) {
            m_base.reset(QPlatformThemeFactory::create(name));
        }
        // Created while the application object is still being built, so it
        // cannot tell a QApplication yet; only Qt Widgets apps have QMenus.
        const QString program = QFileInfo(QCoreApplication::applicationFilePath()).fileName();
        if (bridged(program)) {
            m_bridge = std::make_unique<ticktock::qtbridge::MenuBridge>();
            qCInfo(lcBridge, "tick-tock Qt bridge: on in %s", qPrintable(program));
        } else {
            qCInfo(lcBridge, "tick-tock Qt bridge: off in %s", qPrintable(program));
        }
    }

    QPlatformMenuItem *createPlatformMenuItem() const override
    {
        return m_base ? m_base->createPlatformMenuItem() : QPlatformTheme::createPlatformMenuItem();
    }
    QPlatformMenu *createPlatformMenu() const override
    {
        if (QPlatformMenu *menu = m_base ? m_base->createPlatformMenu() : QPlatformTheme::createPlatformMenu()) {
            return menu; // the base theme's own: never replaced
        }
        // Qt Quick's native menus (Popup.Native) as pies (platformmenu.h).
        // Off with TICKTOCK_QTBRIDGE_QUICK=0; only with the host on the bus,
        // so without it Qt shows its own popup as before.
        if (m_bridge && qEnvironmentVariable("TICKTOCK_QTBRIDGE_QUICK") != u"0"_s && ticktock::qtbridge::contextPieHostPresent()) {
            return new ticktock::qtbridge::PlatformMenu;
        }
        return nullptr;
    }
    QPlatformMenuBar *createPlatformMenuBar() const override
    {
        // With the bridge, Qt apps keep their menu bar in the window; the
        // menu-bar pie gets it from the bridge (ContextService::
        // ExportMenuBar), not from the global menu's registrar, which then
        // only serves apps that are not Qt (maintainer decision on live walk
        // LW-72).
        if (m_bridge) {
            return nullptr;
        }
        return m_base ? m_base->createPlatformMenuBar() : QPlatformTheme::createPlatformMenuBar();
    }
    void showPlatformMenuBar() override
    {
        if (m_base) {
            m_base->showPlatformMenuBar();
        }
    }
    bool usePlatformNativeDialog(DialogType type) const override
    {
        return m_base ? m_base->usePlatformNativeDialog(type) : QPlatformTheme::usePlatformNativeDialog(type);
    }
    QPlatformDialogHelper *createPlatformDialogHelper(DialogType type) const override
    {
        return m_base ? m_base->createPlatformDialogHelper(type) : QPlatformTheme::createPlatformDialogHelper(type);
    }
    QPlatformSystemTrayIcon *createPlatformSystemTrayIcon() const override
    {
        return m_base ? m_base->createPlatformSystemTrayIcon() : QPlatformTheme::createPlatformSystemTrayIcon();
    }
    Qt::ColorScheme colorScheme() const override
    {
        return m_base ? m_base->colorScheme() : QPlatformTheme::colorScheme();
    }
    void requestColorScheme(Qt::ColorScheme scheme) override
    {
        if (m_base) {
            m_base->requestColorScheme(scheme);
        } else {
            QPlatformTheme::requestColorScheme(scheme);
        }
    }
#if QT_VERSION >= QT_VERSION_CHECK(6, 10, 0)
    Qt::ContrastPreference contrastPreference() const override
    {
        return m_base ? m_base->contrastPreference() : QPlatformTheme::contrastPreference();
    }
#endif
    const QPalette *palette(Palette type) const override
    {
        return m_base ? m_base->palette(type) : QPlatformTheme::palette(type);
    }
    const QFont *font(Font type) const override
    {
        return m_base ? m_base->font(type) : QPlatformTheme::font(type);
    }
    QVariant themeHint(ThemeHint hint) const override
    {
        return m_base ? m_base->themeHint(hint) : QPlatformTheme::themeHint(hint);
    }
    QPixmap standardPixmap(StandardPixmap sp, const QSizeF &size) const override
    {
        return m_base ? m_base->standardPixmap(sp, size) : QPlatformTheme::standardPixmap(sp, size);
    }
    QIcon fileIcon(const QFileInfo &fileInfo, IconOptions options) const override
    {
        return m_base ? m_base->fileIcon(fileInfo, options) : QPlatformTheme::fileIcon(fileInfo, options);
    }
    QIconEngine *createIconEngine(const QString &iconName) const override
    {
        return m_base ? m_base->createIconEngine(iconName) : QPlatformTheme::createIconEngine(iconName);
    }
    QList<QKeySequence> keyBindings(QKeySequence::StandardKey key) const override
    {
        return m_base ? m_base->keyBindings(key) : QPlatformTheme::keyBindings(key);
    }
    QString standardButtonText(int button) const override
    {
        return m_base ? m_base->standardButtonText(button) : QPlatformTheme::standardButtonText(button);
    }
    QKeySequence standardButtonShortcut(int button) const override
    {
        return m_base ? m_base->standardButtonShortcut(button) : QPlatformTheme::standardButtonShortcut(button);
    }

private:
    /// Whether this program's menus become pies. The session sets the theme
    /// for every Qt program (tick-tock-shell#26), but some draw menus that
    /// are not the app's context menus or open pies of their own: KWin (its
    /// window menu goes to the window pie through ticktock-titlebar),
    /// plasmashell (the Table and widgets have their own pies), and the
    /// context pie host itself. TICKTOCK_QTBRIDGE_SKIP replaces the list
    /// (program names, comma separated; empty bridges every program).
    static bool bridged(const QString &program)
    {
        const QString list = qEnvironmentVariableIsSet("TICKTOCK_QTBRIDGE_SKIP")
            ? qEnvironmentVariable("TICKTOCK_QTBRIDGE_SKIP")
            : u"kwin_wayland,kwin_x11,kwin_wayland_wrapper,plasmashell,tick-tock-context-pies"_s;
        return !list.split(u',', Qt::SkipEmptyParts).contains(program);
    }

    std::unique_ptr<QPlatformTheme> m_base;
    std::unique_ptr<ticktock::qtbridge::MenuBridge> m_bridge;
};
} // namespace

class TickTockThemePlugin : public QPlatformThemePlugin
{
    Q_OBJECT
    Q_PLUGIN_METADATA(IID QPlatformThemeFactoryInterface_iid FILE "metadata.json")

public:
    QPlatformTheme *create(const QString &key, const QStringList &) override
    {
        if (key.compare(u"ticktock"_s, Qt::CaseInsensitive) != 0) {
            return nullptr;
        }
        // This theme uses Qt's private Gui API, which has no compatibility
        // promise between Qt releases: on a Qt other than the one it was built
        // with, it refuses (audit SH-03). Qt then takes the next theme of its
        // list, KDE's in a Plasma session, so apps keep working, with their
        // own menus instead of pies, until Tick-Tock is rebuilt.
        // TICKTOCK_TEST_QT_VERSION stands in for the running Qt (tests).
        const QByteArray running = qEnvironmentVariableIsSet("TICKTOCK_TEST_QT_VERSION") ? qgetenv("TICKTOCK_TEST_QT_VERSION") : QByteArray(qVersion());
        if (running != QByteArrayLiteral(QT_VERSION_STR)) {
            qWarning("tick-tock Qt bridge: built with Qt %s but running on Qt %s; the ticktock platform theme stays off until Tick-Tock is rebuilt",
                     QT_VERSION_STR, running.constData());
            return nullptr;
        }
        return new ProxyTheme;
    }
};

#include "plugin.moc"

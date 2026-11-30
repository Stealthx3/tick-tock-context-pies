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

#include <QApplication>
#include <QFileInfo>
#include <QIcon>
#include <QKeySequence>
#include <QPixmap>
#include <QVariant>
#include <qpa/qplatformtheme.h>
#include <qpa/qplatformthemefactory_p.h>
#include <qpa/qplatformthemeplugin.h>

#include <memory>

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
        m_bridge = std::make_unique<ticktock::qtbridge::MenuBridge>();
    }

    QPlatformMenuItem *createPlatformMenuItem() const override
    {
        return m_base ? m_base->createPlatformMenuItem() : QPlatformTheme::createPlatformMenuItem();
    }
    QPlatformMenu *createPlatformMenu() const override
    {
        return m_base ? m_base->createPlatformMenu() : QPlatformTheme::createPlatformMenu();
    }
    QPlatformMenuBar *createPlatformMenuBar() const override
    {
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
        return key.compare(u"ticktock"_s, Qt::CaseInsensitive) == 0 ? new ProxyTheme : nullptr;
    }
};

#include "plugin.moc"

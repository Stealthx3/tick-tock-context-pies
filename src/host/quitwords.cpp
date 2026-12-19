// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "quitwords.h"

#include <contextmenu.h>

#include <QLibraryInfo>
#include <QString>
#include <QTranslator>

#include <algorithm>

#include <libintl.h>

using namespace Qt::StringLiterals;

namespace ticktock::contextpies
{

namespace
{
void add(std::vector<std::string> &words, const std::string &word)
{
    if (!word.empty() && std::find(words.begin(), words.end(), word) == words.end()) {
        words.push_back(word);
    }
}

/// A message of another program's gettext catalog, in the process's language
/// (glibc's own gettext: no library to link); empty when not translated.
std::string fromCatalog(const char *domain, const char *message, char marker)
{
    bind_textdomain_codeset(domain, "UTF-8");
    const char *const translated = dgettext(domain, message);
    return translated == message ? std::string() : stripMnemonic(translated, marker);
}
} // namespace

std::vector<std::string> qtQuitWords(const QLocale &locale)
{
    std::vector<std::string> words;
    QTranslator qt;
    if (qt.load(locale, u"qtbase"_s, u"_"_s, QLibraryInfo::path(QLibraryInfo::TranslationsPath))) {
        // Written for macOS, whose menus name the app; every language has them.
        add(words, qt.translate("MAC_APPLICATION_MENU", "Quit %1").toStdString());
        add(words, qt.translate("QCocoaMenuItem", "Quit").toStdString());
    }
    return words;
}

const std::vector<std::string> &quitWords()
{
    static const std::vector<std::string> words = [] {
        std::vector<std::string> w = qtQuitWords(QLocale());
        add(w, fromCatalog("kconfigwidgets6", "&Quit", '&')); // KStandardAction
        add(w, fromCatalog("gtk30", "Stock label\004_Quit", '_')); // GTK_STOCK_QUIT
        return w;
    }();
    return words;
}

} // namespace ticktock::contextpies

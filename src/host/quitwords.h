// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include <contextmenu.h>

#include <QLocale>

#include <string>
#include <vector>

namespace ticktock::contextpies
{

/// How apps say Quit in the person's language (SourceMenu::quitWords), from
/// the translations that are installed: KDE's and GTK's "Quit" and Qt's
/// "Quit %1", where "%1" is the app's name. Mnemonics removed; without the
/// English, which the core knows. Read once per process.
const std::vector<std::string> &quitWords();

/// Qt's part of them for a language, by its qtbase translation.
std::vector<std::string> qtQuitWords(const QLocale &locale);

/// How apps say Delete, Clear and Reset in the person's language
/// (SourceMenu::eraseWords): KDE's standard buttons and GTK's stock items.
/// Without the English. Read once per process.
const EraseWords &eraseWords();

/// KDE's part of them for a language, by KWidgetsAddons' translation.
EraseWords kdeEraseWords(const QLocale &locale);

} // namespace ticktock::contextpies

// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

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

} // namespace ticktock::contextpies

// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// When a readable menu opens as the themed classic list instead of the pie
// (rule 2.41): with Shift held on a right-click, for the apps listed, or
// system-wide. The settings are read by the host (ticktockrc, group
// [ContextMenus]: Style=pie|list, ListApps=<desktop file ids>; maintainer
// decision 45/18 of 2026-12-01); this is only the rule, with no Qt.

#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace ticktock::contextpies
{

/// The classic-list settings, as the host read them.
struct ClassicListSettings {
    bool systemWide = false; ///< Style=list: every readable menu opens as the list.
    std::vector<std::string> apps; ///< ListApps: desktop file ids whose menus open as the list.
};

/// A desktop file id without a trailing ".desktop", so "org.kde.dolphin" and
/// "org.kde.dolphin.desktop" name the same app.
std::string_view desktopIdStem(std::string_view id);

/// The menu of `app` (a desktop file id; empty when unknown) opens as the
/// classic list: system-wide, or `app` is in the list. `asked`: Shift held on
/// the right-click that opened it.
bool opensAsClassicList(const ClassicListSettings &settings, std::string_view app, bool asked = false);

} // namespace ticktock::contextpies

// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The three members of KWin's UserActionsMenu (src/useractions.h in KWin) the
// title bar hook calls. KWin installs useractions.h, but it includes headers
// KWin does not install (ui_shortcutdialog.h, useractionprompt.h), so it
// cannot be included from outside. These are KWin's exported, non-virtual
// members, called through the pointer Workspace::userActionsMenu() returns;
// the hook never creates the class or touches its data. Checked against the
// symbols of KWin 6.8.3 and 6.6.7 (docs/status.md, the title bar hook).

#pragma once

#include <kwin_export.h>

namespace KWin
{
class Window;

class KWIN_EXPORT UserActionsMenu
{
public:
    bool hasWindow() const;
    bool isMenuWindow(const Window *window) const;
    void close();
};
}

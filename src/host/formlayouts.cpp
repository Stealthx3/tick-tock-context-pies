// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "formlayouts.h"

#ifdef TICKTOCK_WITH_PIEENGINE
#include <menuformat.h>
#endif

namespace ticktock::contextpies
{

QString withFormLayouts(const QString &document, const char *id)
{
#ifdef TICKTOCK_WITH_PIEENGINE
    pieengine::MenuReadResult read = pieengine::readMenu(document.toStdString());
    if (read.menu) {
        const pieengine::MenuItem before = read.menu->root;
        pieengine::applyPieLayouts(*read.menu, id);
        // Rewritten only when something was added.
        if (!(read.menu->root == before)) {
            return QString::fromStdString(pieengine::writeMenu(*read.menu, false));
        }
    }
#else
    Q_UNUSED(id)
#endif
    return document;
}

} // namespace ticktock::contextpies

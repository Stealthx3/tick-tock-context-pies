// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// An editable pie's order per form: Fan and Half-fan in System Settings
// (ticktockrc [Layouts] <pie id>@fan and @corner; tick-tock-pie-engine#66).

#pragma once

#include <QString>

namespace ticktock::contextpies
{

/// `document` with pie `id`'s fan and corner orders, for the engine to apply
/// when the pie opens in that form. Unchanged when there are none, or when
/// this was built without the pie engine's core.
QString withFormLayouts(const QString &document, const char *id);

} // namespace ticktock::contextpies

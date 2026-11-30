# SPDX-FileCopyrightText: Tick-Tock contributors
# SPDX-License-Identifier: GPL-2.0-or-later

# ticktock-titlebar: the one compiled KWin exception the standing rules allow
# (case study p. 44): the title bar's context trigger hands over to the window
# pie (titlebarhook.cpp). Built against the installed KWin, which it must match
# release for release (KWin's plugin interface carries its version).
kcoreaddons_add_plugin(ticktock-titlebar SOURCES titlebarhook.cpp INSTALL_NAMESPACE "kwin/plugins")
target_link_libraries(ticktock-titlebar PRIVATE KWin::kwin Qt6::DBus Qt6::Widgets)
# KWin's headers use C++23 (std::expected).
set_target_properties(ticktock-titlebar PROPERTIES CXX_STANDARD 23)


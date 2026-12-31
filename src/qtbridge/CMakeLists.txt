# SPDX-FileCopyrightText: Tick-Tock contributors
# SPDX-License-Identifier: GPL-2.0-or-later

# The Tick-Tock Qt platform theme (PROTOTYPE): QT_QPA_PLATFORMTHEME=ticktock.
# A proxy for the "kde" theme that hands Qt Widgets context menus to the
# context pie host over DBusMenu (menubridge.h). Qt's private Gui API: built
# per Qt version, as plasma-integration is.
qt_add_plugin(ticktock-platformtheme SHARED CLASS_NAME TickTockThemePlugin
    plugin.cpp menubridge.cpp menubridge.h platformmenu.cpp platformmenu.h contextservice.cpp contextservice.h
    viewselection.cpp viewselection.h heldstroke.cpp heldstroke.h keyboardback.cpp keyboardback.h)
set_target_properties(ticktock-platformtheme PROPERTIES
    OUTPUT_NAME ticktock
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/platformthemes")
# Qt Quick: to find a Qt Quick menu open in a scene (menubridge.cpp). Plasma's
# own platform theme already loads it into every app.
target_link_libraries(ticktock-platformtheme PRIVATE Qt6::GuiPrivate Qt6::Widgets Qt6::DBus Qt6::Quick)
# KService: which app an entry starts (../host/appofaction.h). KIO, which
# Plasma's own platform theme loads into every app, already brings it.
target_link_libraries(ticktock-platformtheme PRIVATE KF6::Service)
target_include_directories(ticktock-platformtheme PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../host")
install(TARGETS ticktock-platformtheme DESTINATION ${KDE_INSTALL_QTPLUGINDIR}/platformthemes)

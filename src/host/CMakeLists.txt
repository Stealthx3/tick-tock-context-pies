# SPDX-FileCopyrightText: Tick-Tock contributors
# SPDX-License-Identifier: GPL-2.0-or-later

# Host layer: reading the menus apps publish (DBusMenu, QMenu, KFileItemActions)
# and the program that opens them as pies on a layer-shell surface.

# The readers. Not installed yet: in the integration build other components
# (The Timepiece's tray app pie) can link TickTock::ContextPiesHost directly.
add_library(tick_tock_contextpies_host STATIC menureaders.cpp menureaders.h appofaction.h quitwords.cpp quitwords.h formlayouts.cpp formlayouts.h latecontent.cpp latecontent.h menuwatch.cpp menuwatch.h keyboardhandover.cpp keyboardhandover.h onscreenkeyboard.cpp onscreenkeyboard.h)
add_library(TickTock::ContextPiesHost ALIAS tick_tock_contextpies_host)
set_target_properties(tick_tock_contextpies_host PROPERTIES POSITION_INDEPENDENT_CODE ON AUTOMOC ON)
target_include_directories(tick_tock_contextpies_host PUBLIC "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>")
target_link_libraries(tick_tock_contextpies_host
    PUBLIC TickTock::ContextPiesCore Qt6::Widgets Qt6::DBus
    PRIVATE KF6::KIOWidgets KF6::KIOCore KF6::Service Wayland::Client)
# The editable pies' Fan and Half-fan orders (formlayouts.h) are written into
# the menu with the pie engine's core: in the same build, or installed.
if(NOT TARGET TickTock::PieEngineCore)
    find_package(TickTockPieEngine 0.1 QUIET)
endif()
if(TARGET TickTock::PieEngineCore)
    target_link_libraries(tick_tock_contextpies_host PRIVATE TickTock::PieEngineCore)
    target_compile_definitions(tick_tock_contextpies_host PRIVATE TICKTOCK_WITH_PIEENGINE)
else()
    message(STATUS "tick-tock-context-pies: no pie engine core; Fan and Half-fan layouts are ignored")
endif()

# tick-tock-context-pies: org.ticktock.ContextPies on the session bus (main.cpp).
# It loads org.ticktock.contextpies, org.ticktock.pieengine,
# org.ticktock.controls and org.ticktock.input at run time.
add_executable(tick-tock-context-pies main.cpp pieinvoke.h)
# The settings in ticktockrc (KConfigXT; decision 45/18 of 2026-12-01).
kconfig_add_kcfg_files(tick-tock-context-pies contextmenusettings.kcfgc)
# The schema, installed, so the Tick-Tock modules in System Settings can read
# and write [ContextMenus] through it (tick-tock-themes docs/settings-conventions.md).
install(FILES contextmenusettings.kcfg DESTINATION ${KDE_INSTALL_KCFGDIR})
# The fixed pies System Settings may arrange (tick-tock-themes docs/pie-layouts.md).
install(FILES pies/window.json pies/window.move-to.json pies/file.json pies/folder.json pies/folder-view.json pies/image.json
    pies/text.json pies/link.json pies/app.json pies/game.json DESTINATION ${KDE_INSTALL_DATADIR}/tick-tock/pies)
qt_add_resources(tick-tock-context-pies contextpieshost_qml
    PREFIX "/qt/qml/org/ticktock/contextpieshost"
    FILES ContextPieSurface.qml ContextPieSearch.qml)
target_link_libraries(tick-tock-context-pies PRIVATE
    TickTock::ContextPiesHost Qt6::Quick Qt6::Qml LayerShellQt::Interface KF6::KIOWidgets KF6::KIOCore KF6::KIOGui KF6::ConfigGui KF6::WindowSystem)
# Restart after a crash (KCrash's AutoRestart), as tick-tock-home does.
# Only with the pie engine's shared crash-loop guard (TickTock::CrashGuard,
# audit SH-C2): an AutoRestart without it could restart a crash loop forever.
find_package(KF6Crash ${KF_MIN_VERSION} QUIET)
if(TARGET KF6::Crash AND NOT TARGET TickTock::CrashGuard)
    find_package(TickTockPieEngine 0.1 QUIET)
endif()
if(TARGET KF6::Crash AND NOT TARGET TickTock::CrashGuard)
    message(STATUS "tick-tock-context-pies: no TickTock::CrashGuard (tick-tock-pie-engine); built without crash restart")
endif()
if(TARGET KF6::Crash AND TARGET TickTock::CrashGuard)
    target_link_libraries(tick-tock-context-pies PRIVATE KF6::Crash TickTock::CrashGuard)
    target_compile_definitions(tick-tock-context-pies PRIVATE TICKTOCK_HAVE_KCRASH=1)
endif()
# The menu-bar pie (ShowMenuBar) reads the windows' app menus through
# Plasma's task manager library (the appmenu protocol); without it, no window
# has a menu bar.
if(TARGET PW::LibTaskManager)
    target_link_libraries(tick-tock-context-pies PRIVATE PW::LibTaskManager)
    target_compile_definitions(tick-tock-context-pies PRIVATE TICKTOCK_HAVE_TASKMANAGER=1)
else()
    message(STATUS "tick-tock-context-pies: no LibTaskManager; ShowMenuBar finds no menu bars")
endif()
install(TARGETS tick-tock-context-pies ${KDE_INSTALL_TARGETS_DEFAULT_ARGS})
# Without it, KWin refuses the host the window list in a real session.
install(FILES "${TICKTOCK_CONTEXTPIES_DESKTOP_FILE}" DESTINATION ${KDE_INSTALL_APPDIR})

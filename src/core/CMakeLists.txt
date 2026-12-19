# SPDX-FileCopyrightText: Tick-Tock contributors
# SPDX-License-Identifier: GPL-2.0-or-later

add_library(tick_tock_contextpies_core STATIC
    version.cpp
    contextmenu.cpp contextmenu.h
    commonfirst.cpp commonfirst.h
    quitentry.cpp quitentry.h
    eraseentry.cpp eraseentry.h
    slotmemory.cpp slotmemory.h
    windowpie.cpp windowpie.h
    categoryparts.cpp categoryparts.h
    filepie.cpp filepie.h
    viewpie.cpp viewpie.h
    textpie.cpp textpie.h
    linkpie.cpp linkpie.h
    appiconpie.cpp appiconpie.h
    gamepie.cpp gamepie.h
    imagepie.cpp imagepie.h
    layout.cpp layout.h
    classiclist.cpp classiclist.h
)
add_library(TickTock::ContextPiesCore ALIAS tick_tock_contextpies_core)
set_target_properties(tick_tock_contextpies_core PROPERTIES
    EXPORT_NAME ContextPiesCore
    POSITION_INDEPENDENT_CODE ON
)
target_include_directories(tick_tock_contextpies_core PUBLIC
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>"
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_BINARY_DIR}>"
    "$<INSTALL_INTERFACE:${KDE_INSTALL_INCLUDEDIR}/TickTock/ContextPies>"
)
target_compile_features(tick_tock_contextpies_core PUBLIC cxx_std_20)

install(TARGETS tick_tock_contextpies_core EXPORT TickTockContextPiesTargets ${KDE_INSTALL_TARGETS_DEFAULT_ARGS})
install(FILES
    ticktock_contextpies.h
    contextmenu.h
    quitentry.h
    eraseentry.h
    slotmemory.h
    windowpie.h
    filepie.h
    textpie.h
    linkpie.h
    appiconpie.h
    gamepie.h
    imagepie.h
    layout.h
    classiclist.h
    "${CMAKE_CURRENT_BINARY_DIR}/ticktock_contextpies_version.h"
    DESTINATION "${KDE_INSTALL_INCLUDEDIR}/TickTock/ContextPies"
)

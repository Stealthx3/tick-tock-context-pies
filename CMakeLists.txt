# SPDX-FileCopyrightText: Tick-Tock contributors
# SPDX-License-Identifier: GPL-2.0-or-later

cmake_minimum_required(VERSION 3.24)

project(TickTockContextPies VERSION 0.1.0 LANGUAGES CXX)

# Minimums: the oldest stack the supported Plasma range can bring (see
# tick-tock-shell/docs/status.md, "Toolchain minimums", an open point).
set(QT_MIN_VERSION "6.8.0")
set(KF_MIN_VERSION "6.13.0")

find_package(ECM ${KF_MIN_VERSION} REQUIRED NO_MODULE)
list(APPEND CMAKE_MODULE_PATH ${ECM_MODULE_PATH})

include(KDEInstallDirs6)
include(KDECompilerSettings NO_POLICY_SCOPE)
# Strict string casts for every target here, tests included, whatever ECM's
# compiler-settings level sets (tick-tock-timepiece#125, tick-tock-pie-engine#100).
add_compile_definitions(QT_NO_CAST_FROM_ASCII QT_NO_CAST_TO_ASCII QT_NO_URL_CAST_FROM_STRING)
if(PROJECT_IS_TOP_LEVEL)
    # Global settings (uninstall target, output folders) belong to the top level
    # only; tick-tock-shell includes this project with FetchContent.
    include(KDECMakeSettings)
endif()
include(ECMSetupVersion)
include(ECMQmlModule)
include(CMakePackageConfigHelpers)
include(FeatureSummary)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(TICKTOCK_BUILD_RENDERER "Build the renderer layer (QML module on Qt Quick)" ON)
option(TICKTOCK_BUILD_HOST "Build the Plasma host layer where a component has one" ON)
option(TICKTOCK_BUILD_KWIN_HOOK "Build the title bar hook, the one compiled KWin exception" OFF)

ecm_setup_version(PROJECT
    VARIABLE_PREFIX TICKTOCK_CONTEXTPIES
    VERSION_HEADER "${CMAKE_CURRENT_BINARY_DIR}/src/core/ticktock_contextpies_version.h"
    PACKAGE_VERSION_FILE "${CMAKE_CURRENT_BINARY_DIR}/TickTockContextPiesConfigVersion.cmake"
    COMPATIBILITY SameMinorVersion
)

# Core layer: C++ standard library only, no Qt GUI and no Plasma.
add_subdirectory(src/core)

# Renderer layer: a QML module on Qt 6 (KDE Frameworks join as they are needed).
if(TICKTOCK_BUILD_RENDERER)
    find_package(Qt6 ${QT_MIN_VERSION} REQUIRED COMPONENTS Core Qml Quick)
    add_subdirectory(src/renderer)
endif()

# Host layer: the readers (DBusMenu, QMenu, KFileItemActions) and the program
# that opens context pies. KDE Frameworks and layer-shell-qt; no libplasma.
# The host's desktop file, generated here so the Plasma-free build can test it;
# src/host installs it.
set(TICKTOCK_CONTEXTPIES_DESKTOP_FILE "${CMAKE_CURRENT_BINARY_DIR}/org.ticktock.contextpies.desktop")
configure_file(src/host/org.ticktock.contextpies.desktop.in "${TICKTOCK_CONTEXTPIES_DESKTOP_FILE}" @ONLY)

if(TICKTOCK_BUILD_HOST)
    find_package(Qt6 ${QT_MIN_VERSION} REQUIRED COMPONENTS Core DBus Widgets Qml Quick)
    find_package(KF6 ${KF_MIN_VERSION} REQUIRED COMPONENTS KIO Config WindowSystem)
    find_package(LayerShellQt REQUIRED)
    find_package(Wayland REQUIRED COMPONENTS Client) # wl_display.sync (keyboardhandover.h)
    find_package(LibTaskManager QUIET) # plasma-workspace: the menu-bar pie
    add_subdirectory(src/host)
    # The Qt platform theme bridge (prototype), when Qt's private Gui headers are installed.
    find_package(Qt6 ${QT_MIN_VERSION} QUIET COMPONENTS GuiPrivate)
    if(TARGET Qt6::GuiPrivate)
        add_subdirectory(src/qtbridge)
    else()
        message(STATUS "tick-tock-context-pies: no Qt private Gui headers; the Qt bridge (src/qtbridge) is left out")
    endif()
    # The title bar hook (src/kwinplugin): the one compiled KWin exception the
    # standing rules allow, a stopgap until KWin carries windowMenuRequested
    # (patches/kwin/0001). Only on request; never because KWin's files are there.
    if(TICKTOCK_BUILD_KWIN_HOOK)
        find_package(KWin QUIET)
        find_package(KF6 ${KF_MIN_VERSION} QUIET COMPONENTS CoreAddons Config WindowSystem)
        if(NOT TARGET KWin::kwin)
            # KWin's CMake package also asks for the Vulkan headers, which a
            # plugin that never draws does not need: use the installed headers
            # and library.
            find_path(TICKTOCK_KWIN_INCLUDE_DIR plugin.h PATH_SUFFIXES kwin)
            find_library(TICKTOCK_KWIN_LIBRARY NAMES kwin)
            if(TICKTOCK_KWIN_INCLUDE_DIR AND TICKTOCK_KWIN_LIBRARY AND TARGET KF6::ConfigCore AND TARGET KF6::WindowSystem)
                add_library(ticktock_kwin INTERFACE)
                target_include_directories(ticktock_kwin SYSTEM INTERFACE "${TICKTOCK_KWIN_INCLUDE_DIR}")
                target_link_libraries(ticktock_kwin INTERFACE "${TICKTOCK_KWIN_LIBRARY}" Qt6::Gui Qt6::Quick KF6::ConfigCore KF6::CoreAddons KF6::WindowSystem)
                add_library(KWin::kwin ALIAS ticktock_kwin)
            endif()
        endif()
        if(NOT TARGET KWin::kwin OR NOT TARGET KF6::CoreAddons)
            message(FATAL_ERROR "TICKTOCK_BUILD_KWIN_HOOK is ON, but KWin's development files (kwin/plugin.h and libkwin) or KF6 CoreAddons, Config and WindowSystem were not found")
        endif()
        add_subdirectory(src/kwinplugin)
    endif()
endif()

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()

# Exported, versioned CMake package: find_package(TickTockContextPies 0.1 REQUIRED)
set(CMAKECONFIG_INSTALL_DIR "${KDE_INSTALL_CMAKEPACKAGEDIR}/TickTockContextPies")
configure_package_config_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/cmake/TickTockContextPiesConfig.cmake.in"
    "${CMAKE_CURRENT_BINARY_DIR}/TickTockContextPiesConfig.cmake"
    INSTALL_DESTINATION "${CMAKECONFIG_INSTALL_DIR}"
)
install(FILES
    "${CMAKE_CURRENT_BINARY_DIR}/TickTockContextPiesConfig.cmake"
    "${CMAKE_CURRENT_BINARY_DIR}/TickTockContextPiesConfigVersion.cmake"
    DESTINATION "${CMAKECONFIG_INSTALL_DIR}"
)
install(EXPORT TickTockContextPiesTargets
    NAMESPACE TickTock::
    FILE TickTockContextPiesTargets.cmake
    DESTINATION "${CMAKECONFIG_INSTALL_DIR}"
)

if(PROJECT_IS_TOP_LEVEL)
    feature_summary(WHAT ALL INCLUDE_QUIET_PACKAGES FATAL_ON_MISSING_REQUIRED_PACKAGES)
endif()

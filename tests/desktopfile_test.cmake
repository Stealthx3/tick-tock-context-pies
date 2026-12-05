# SPDX-FileCopyrightText: Tick-Tock contributors
# SPDX-License-Identifier: GPL-2.0-or-later

# KWin matches a client to its desktop file by the canonical path of Exec's
# first word before granting X-KDE-Wayland-Interfaces.
file(STRINGS "${DESKTOP_FILE}" _exec REGEX "^Exec=")
string(REGEX REPLACE "^Exec=([^ ]*).*$" "\\1" _program "${_exec}")
if(NOT IS_ABSOLUTE "${_program}")
    message(FATAL_ERROR "Exec is not absolute: '${_program}'")
endif()
if(NOT _program STREQUAL "${BINDIR}/tick-tock-context-pies")
    message(FATAL_ERROR "Exec is '${_program}', the program installs to ${BINDIR}")
endif()
file(STRINGS "${DESKTOP_FILE}" _interfaces REGEX "^X-KDE-Wayland-Interfaces=.*org_kde_plasma_window_management")
if(NOT _interfaces)
    message(FATAL_ERROR "no X-KDE-Wayland-Interfaces=org_kde_plasma_window_management")
endif()
if(HOST)
    file(REMOVE_RECURSE "${STAGE}")
    execute_process(COMMAND ${CMAKE_COMMAND} -E env "DESTDIR=${STAGE}" ${CMAKE_COMMAND} --install "${BUILD_DIR}"
        OUTPUT_QUIET COMMAND_ERROR_IS_FATAL ANY)
    foreach(_file "${_program}" "${APPDIR}/org.ticktock.contextpies.desktop")
        if(NOT EXISTS "${STAGE}${_file}")
            message(FATAL_ERROR "not installed: ${_file}")
        endif()
    endforeach()
endif()

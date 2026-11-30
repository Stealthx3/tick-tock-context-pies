# SPDX-FileCopyrightText: Tick-Tock contributors
# SPDX-License-Identifier: GPL-2.0-or-later

# Milestone M0 placeholder test: the core reports the project version.
add_executable(contextpies_core_version_test core_version_test.cpp)
target_link_libraries(contextpies_core_version_test PRIVATE TickTock::ContextPiesCore)
target_compile_definitions(contextpies_core_version_test PRIVATE EXPECTED_VERSION="${PROJECT_VERSION}")
add_test(NAME tick-tock-context-pies.core.version COMMAND contextpies_core_version_test)

# Translating source menus (rules 2.20 to 2.31), stable ids and slot memory,
# and the window and menu-bar pies (rules 2.36, 2.40). With the pie engine in
# the same build (the tick-tock-shell integration build) or installed, every
# document also goes through the engine's own reader.
if(NOT TARGET TickTock::PieEngineCore)
    find_package(TickTockPieEngine 0.1 QUIET)
endif()
foreach(_t translation windowpie)
    add_executable(contextpies_${_t}_test ${_t}_test.cpp)
    target_link_libraries(contextpies_${_t}_test PRIVATE TickTock::ContextPiesCore)
    if(TARGET TickTock::PieEngineCore)
        target_link_libraries(contextpies_${_t}_test PRIVATE TickTock::PieEngineCore)
        target_compile_definitions(contextpies_${_t}_test PRIVATE TICKTOCK_WITH_PIEENGINE)
    endif()
    add_test(NAME tick-tock-context-pies.core.${_t} COMMAND contextpies_${_t}_test)
endforeach()
if(TARGET TickTock::PieEngineCore)
    message(STATUS "tick-tock-context-pies: the core tests validate with the pie engine")
endif()

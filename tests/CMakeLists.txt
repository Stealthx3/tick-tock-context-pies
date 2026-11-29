# SPDX-FileCopyrightText: Tick-Tock contributors
# SPDX-License-Identifier: GPL-2.0-or-later

# Milestone M0 placeholder test: the core reports the project version.
add_executable(contextpies_core_version_test core_version_test.cpp)
target_link_libraries(contextpies_core_version_test PRIVATE TickTock::ContextPiesCore)
target_compile_definitions(contextpies_core_version_test PRIVATE EXPECTED_VERSION="${PROJECT_VERSION}")
add_test(NAME tick-tock-context-pies.core.version COMMAND contextpies_core_version_test)

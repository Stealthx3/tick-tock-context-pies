# SPDX-FileCopyrightText: Tick-Tock contributors
# SPDX-License-Identifier: GPL-2.0-or-later

# Renderer layer: QML module org.ticktock.contextpies. Depends on Qt and the core, never on Plasma.
ecm_add_qml_module(TickTockContextPiesQml URI "org.ticktock.contextpies" VERSION 0.1 GENERATE_PLUGIN_SOURCE)
target_sources(TickTockContextPiesQml PRIVATE moduleinfo.cpp moduleinfo.h)
# ContextPie.qml imports org.ticktock.pieengine, org.ticktock.controls and
# org.ticktock.input at run time (the shell's integration build or installed).
ecm_target_qml_sources(TickTockContextPiesQml SOURCES ContextPie.qml)
target_link_libraries(TickTockContextPiesQml PRIVATE Qt6::Qml Qt6::Quick TickTock::ContextPiesCore)
ecm_finalize_qml_module(TickTockContextPiesQml DESTINATION ${KDE_INSTALL_QMLDIR})

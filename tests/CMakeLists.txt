# SPDX-FileCopyrightText: Tick-Tock contributors
# SPDX-License-Identifier: GPL-2.0-or-later

# Milestone M0 placeholder test: the core reports the project version.
add_executable(contextpies_core_version_test core_version_test.cpp)
target_link_libraries(contextpies_core_version_test PRIVATE TickTock::ContextPiesCore)
target_compile_definitions(contextpies_core_version_test PRIVATE EXPECTED_VERSION="${PROJECT_VERSION}")
add_test(NAME tick-tock-context-pies.core.version COMMAND contextpies_core_version_test)

# The host's desktop file: an absolute Exec naming the installed program, and
# the protocol it asks KWin for. With the host built, also installed to a
# staging folder, where Exec must find the program.
add_test(NAME tick-tock-context-pies.host.desktopfile
    COMMAND ${CMAKE_COMMAND}
        "-DDESKTOP_FILE=${TICKTOCK_CONTEXTPIES_DESKTOP_FILE}"
        "-DBINDIR=${KDE_INSTALL_FULL_BINDIR}"
        "-DHOST=${TICKTOCK_BUILD_HOST}"
        "-DBUILD_DIR=${PROJECT_BINARY_DIR}"
        "-DSTAGE=${CMAKE_CURRENT_BINARY_DIR}/desktopfile-stage"
        "-DAPPDIR=${KDE_INSTALL_FULL_APPDIR}"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/desktopfile_test.cmake")

# Translating source menus (rules 2.20 to 2.31), stable ids and slot memory,
# and the window and menu-bar pies (rules 2.36, 2.40). With the pie engine in
# the same build (the tick-tock-shell integration build) or installed, every
# document also goes through the engine's own reader.
if(NOT TARGET TickTock::PieEngineCore)
    find_package(TickTockPieEngine 0.1 QUIET)
endif()
foreach(_t translation commonfirst windowpie filepie viewpie classiclist textpie linkpie appiconpie gamepie imagepie layout ringicons)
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

# A finger on a title bar: the KWin plugin's own logic, without KWin.
add_executable(contextpies_touchhold_test touchhold_test.cpp)
target_include_directories(contextpies_touchhold_test PRIVATE "${PROJECT_SOURCE_DIR}/src/kwinplugin")
add_test(NAME tick-tock-context-pies.kwinplugin.touchhold COMMAND contextpies_touchhold_test)

# The host layer's readers, without D-Bus or a compositor.
if(TICKTOCK_BUILD_HOST)
    add_executable(contextpies_readers_test readers_test.cpp)
    target_link_libraries(contextpies_readers_test PRIVATE TickTock::ContextPiesHost KF6::Service)
    if(TARGET TickTock::PieEngineCore)
        target_link_libraries(contextpies_readers_test PRIVATE TickTock::PieEngineCore)
        target_compile_definitions(contextpies_readers_test PRIVATE TICKTOCK_WITH_PIEENGINE)
    endif()
    add_test(NAME tick-tock-context-pies.host.readers COMMAND contextpies_readers_test)
    set_tests_properties(tick-tock-context-pies.host.readers PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    # What an app puts into its menu after the pie opened.
    add_executable(contextpies_latecontent_test latecontent_test.cpp)
    target_link_libraries(contextpies_latecontent_test PRIVATE TickTock::ContextPiesHost)
    add_test(NAME tick-tock-context-pies.host.latecontent COMMAND contextpies_latecontent_test)
    # What a menu is for, from a view that answers as Dolphin's does.
    add_executable(contextpies_viewselection_test viewselection_test.cpp
        ../src/qtbridge/viewselection.cpp ../src/qtbridge/viewselection.h)
    target_include_directories(contextpies_viewselection_test PRIVATE "${PROJECT_SOURCE_DIR}/src/qtbridge")
    target_link_libraries(contextpies_viewselection_test PRIVATE Qt6::Gui)
    add_test(NAME tick-tock-context-pies.host.viewselection COMMAND contextpies_viewselection_test)
    set_tests_properties(tick-tock-context-pies.host.viewselection PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    # A second finger on the pie ends the stroke of the one that opened it.
    add_executable(contextpies_secondfinger_test secondfinger_test.cpp)
    target_include_directories(contextpies_secondfinger_test PRIVATE "${PROJECT_SOURCE_DIR}/src/host")
    target_link_libraries(contextpies_secondfinger_test PRIVATE Qt6::Gui Qt6::Test)
    add_test(NAME tick-tock-context-pies.host.secondfinger COMMAND contextpies_secondfinger_test)
    set_tests_properties(tick-tock-context-pies.host.secondfinger PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    # A choice from a pie runs in the app once it has the keyboard back (the
    # Qt bridge's; Qt's private Gui API stands in for the compositor).
    if(TARGET Qt6::GuiPrivate)
        add_executable(contextpies_keyboardback_test keyboardback_test.cpp
            ../src/qtbridge/keyboardback.cpp ../src/qtbridge/keyboardback.h)
        target_include_directories(contextpies_keyboardback_test PRIVATE "${PROJECT_SOURCE_DIR}/src/qtbridge")
        target_link_libraries(contextpies_keyboardback_test PRIVATE Qt6::Gui Qt6::GuiPrivate)
        add_test(NAME tick-tock-context-pies.host.keyboardback COMMAND contextpies_keyboardback_test)
        set_tests_properties(tick-tock-context-pies.host.keyboardback PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
        # What waits in the host for the closing pie to give the keyboard back
        # (a Qt app's choice, the on-screen keyboard; the same stand-in for the
        # compositor).
        add_executable(contextpies_keyboardhandover_test keyboardhandover_test.cpp)
        target_link_libraries(contextpies_keyboardhandover_test PRIVATE TickTock::ContextPiesHost Qt6::Gui Qt6::GuiPrivate)
        add_test(NAME tick-tock-context-pies.host.keyboardhandover COMMAND contextpies_keyboardhandover_test)
        set_tests_properties(tick-tock-context-pies.host.keyboardhandover PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    endif()
    if(TARGET TickTock::PieEngineCore)
        add_executable(contextpies_formlayouts_test formlayouts_test.cpp)
        target_link_libraries(contextpies_formlayouts_test PRIVATE TickTock::ContextPiesHost TickTock::PieEngineCore)
        add_test(NAME tick-tock-context-pies.host.formlayouts COMMAND contextpies_formlayouts_test)
    endif()
endif()

# Milestone M5's exit check, end to end, in a headless nested kwin_wayland:
# tray menus over DBusMenu and file actions from KFileItemActions open as pies
# and keep their places (tests/e2e/run-e2e.sh). It needs tick-tock-pie-engine's,
# tick-tock-controls' and tick-tock-input's QML modules: in the same build (the
# tick-tock-shell integration build) or at the folders below (each a folder
# holding the module's folder tree, such as a build's bin), and the matrix data.
set(TICKTOCK_PIEENGINE_QML_DIR "" CACHE PATH "Folder holding the org.ticktock.pieengine QML module, for the end-to-end tests")
set(TICKTOCK_CONTROLS_QML_DIR "" CACHE PATH "Folder holding the org.ticktock.controls QML module, for the end-to-end tests")
set(TICKTOCK_INPUT_QML_DIR "" CACHE PATH "Folder holding the org.ticktock.input QML module, for the end-to-end tests")
set(TICKTOCK_THEMES_QML_DIR "" CACHE PATH "Folder holding the org.ticktock.themes QML module, for the end-to-end tests")
set(TICKTOCK_HOMESEARCH_QML_DIR "" CACHE PATH "Folder holding the org.ticktock.homesearch QML module (the search overlay in a pie), for the end-to-end tests")
set(TICKTOCK_INPUT_MATRIX "" CACHE FILEPATH "tick-tock-input's data/desktop-release1.json, for the end-to-end tests")
if(NOT TICKTOCK_INPUT_MATRIX AND ticktockinput_SOURCE_DIR)
    set(TICKTOCK_INPUT_MATRIX "${ticktockinput_SOURCE_DIR}/data/desktop-release1.json")
endif()
set(_qml_path "${CMAKE_BINARY_DIR}/bin")
foreach(_dir TICKTOCK_PIEENGINE_QML_DIR TICKTOCK_CONTROLS_QML_DIR TICKTOCK_INPUT_QML_DIR TICKTOCK_THEMES_QML_DIR TICKTOCK_HOMESEARCH_QML_DIR)
    if(${_dir})
        set(_qml_path "${_qml_path}:${${_dir}}")
    endif()
endforeach()
find_program(KWIN_WAYLAND_EXECUTABLE kwin_wayland)
find_package(KF6StatusNotifierItem QUIET)
find_package(PlasmaWaylandProtocols QUIET)
if(TICKTOCK_BUILD_HOST AND KWIN_WAYLAND_EXECUTABLE AND TARGET KF6::StatusNotifierItem AND PlasmaWaylandProtocols_FOUND
   AND (TARGET TickTockPieEngineQml OR TICKTOCK_PIEENGINE_QML_DIR) AND (TARGET TickTockControlsQml OR TICKTOCK_CONTROLS_QML_DIR)
   AND (TARGET TickTockInputQml OR TICKTOCK_INPUT_QML_DIR) AND (TARGET TickTockThemesQml OR TICKTOCK_THEMES_QML_DIR) AND TICKTOCK_INPUT_MATRIX)
    enable_language(C)
    find_package(Wayland REQUIRED COMPONENTS Client)
    find_package(WaylandScanner REQUIRED)
    set(_fake_sources e2e/fakeinput.c)
    ecm_add_wayland_client_protocol(_fake_sources
        PROTOCOL ${PLASMA_WAYLAND_PROTOCOLS_DIR}/fake-input.xml
        BASENAME fake-input)
    add_executable(contextpies-fake-input ${_fake_sources})
    set_target_properties(contextpies-fake-input PROPERTIES AUTOMOC OFF LINKER_LANGUAGE C)
    target_link_libraries(contextpies-fake-input PRIVATE Wayland::Client m)
    add_executable(contextpies-test-trayapp e2e/trayapp.cpp)
    target_link_libraries(contextpies-test-trayapp PRIVATE Qt6::Widgets Qt6::DBus Qt6::Qml Qt6::Quick KF6::StatusNotifierItem Wayland::Client)
    # A QQuickWidget scene (System Settings' sidebar is one), for the Qt bridge's in-scene menus.
    find_package(Qt6 ${QT_MIN_VERSION} QUIET COMPONENTS QuickWidgets)
    if(TARGET Qt6::QuickWidgets)
        target_link_libraries(contextpies-test-trayapp PRIVATE Qt6::QuickWidgets)
        target_compile_definitions(contextpies-test-trayapp PRIVATE TICKTOCK_TEST_HAVE_QUICKWIDGETS=1)
    endif()
    set(_cases tray traylive menu files ungroup app tablestroke tablerings screens realapps)
    if(TARGET PW::LibTaskManager)
        list(APPEND _cases menubar) # the host reads app menus through LibTaskManager
    endif()
    set(_kwin_plugins "")
    if(TARGET ticktock-titlebar)
        list(APPEND _cases titlebar titlebartouch titlebarrings)
        set(_kwin_plugins "$<TARGET_FILE_DIR:ticktock-titlebar>/../..")
    endif()
    if(TARGET ticktock-platformtheme)
        list(APPEND _cases longmenu qtbridge quickbridge bridgesession context dialog drop newwindow paste keyboard)
        if(TARGET PW::LibTaskManager)
            list(APPEND _cases menubartoggle) # the window pie's Menu bar item, through the bridge
        endif()
    endif()
    set(_qt_plugins "")
    if(TARGET ticktock-platformtheme)
        set(_qt_plugins "$<TARGET_FILE_DIR:ticktock-platformtheme>/..")
    endif()
    # Preloaded into the host the files case crashes on purpose (CrashForTest,
    # KCrash's restart): no core, no DrKonqi (tick-tock-table#114).
    add_library(contextpies-no-core MODULE e2e/no-core.c)
    set_target_properties(contextpies-no-core PROPERTIES AUTOMOC OFF LINKER_LANGUAGE C PREFIX "")
    foreach(_case ${_cases})
        add_test(NAME tick-tock-context-pies.e2e.${_case}
            COMMAND sh "${CMAKE_CURRENT_SOURCE_DIR}/e2e/run-e2e.sh" ${_case}
                $<TARGET_FILE:tick-tock-context-pies> "${_qml_path}"
                $<TARGET_FILE:contextpies-fake-input> $<TARGET_FILE:contextpies-test-trayapp>
                "${CMAKE_CURRENT_SOURCE_DIR}/e2e" $<TARGET_FILE:contextpies-no-core>)
        set_tests_properties(tick-tock-context-pies.e2e.${_case} PROPERTIES LABELS e2e TIMEOUT 400 SKIP_RETURN_CODE 77
            ENVIRONMENT "TICKTOCK_INPUT_MATRIX=${TICKTOCK_INPUT_MATRIX};TICKTOCK_KWIN_PLUGINS=${_kwin_plugins};TICKTOCK_QT_PLUGINS=${_qt_plugins}")
    endforeach()
elseif(TICKTOCK_BUILD_HOST)
    message(STATUS "tick-tock-context-pies: the end-to-end tests need kwin_wayland, KF6StatusNotifierItem, plasma-wayland-protocols, "
        "the org.ticktock.pieengine, org.ticktock.controls, org.ticktock.input and org.ticktock.themes QML modules and the input matrix; skipped")
endif()

# ContextPie in QML (tests/qml), offscreen: it needs the same QML modules.
find_package(Qt6 ${QT_MIN_VERSION} QUIET COMPONENTS QuickTest)
if(TARGET Qt6::QuickTest AND TARGET TickTockContextPiesQml
   AND (TARGET TickTockPieEngineQml OR TICKTOCK_PIEENGINE_QML_DIR) AND (TARGET TickTockControlsQml OR TICKTOCK_CONTROLS_QML_DIR)
   AND (TARGET TickTockInputQml OR TICKTOCK_INPUT_QML_DIR) AND (TARGET TickTockThemesQml OR TICKTOCK_THEMES_QML_DIR))
    add_executable(contextpies_qml_test contextpie_qmltest.cpp)
    target_link_libraries(contextpies_qml_test PRIVATE Qt6::QuickTest Qt6::Quick)
    set(_imports "")
    string(REPLACE ":" ";" _qml_dirs "${_qml_path}")
    foreach(_d ${_qml_dirs})
        list(APPEND _imports -import "${_d}")
    endforeach()
    add_test(NAME tick-tock-context-pies.renderer.contextpie
        COMMAND contextpies_qml_test -input "${CMAKE_CURRENT_SOURCE_DIR}/qml" ${_imports})
    # Offscreen, with its own config folder: the remembered zoom never
    # touches a real ticktockrc.
    set_tests_properties(tick-tock-context-pies.renderer.contextpie PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;TICKTOCK_INPUT_MATRIX=${TICKTOCK_INPUT_MATRIX};TICKTOCK_HANDHELD=0;XDG_CONFIG_HOME=${CMAKE_CURRENT_BINARY_DIR}/qmltest-config")
    set_target_properties(contextpies_qml_test PROPERTIES AUTOMOC ON)
    # The same pie with a PC handheld's rows of the input matrix.
    add_test(NAME tick-tock-context-pies.renderer.contextpie-handheld
        COMMAND contextpies_qml_test -input "${CMAKE_CURRENT_SOURCE_DIR}/qml/tst_handheld.qml" ${_imports})
    set_tests_properties(tick-tock-context-pies.renderer.contextpie-handheld PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;TICKTOCK_INPUT_MATRIX=${TICKTOCK_INPUT_MATRIX};TICKTOCK_HANDHELD=1;TICKTOCK_INPUT_DEVICE=auto;XDG_CONFIG_HOME=${CMAKE_CURRENT_BINARY_DIR}/qmltest-config-handheld")

    # The host's QMetaObject calls into ContextPie (src/host/pieinvoke.h, Qt
    # Core only, so it runs in the Plasma-free build too): openMenu and
    # openRing resolve and carry the zoom key.
    add_executable(contextpies_pieinvoke_test pieinvoke_test.cpp)
    target_include_directories(contextpies_pieinvoke_test PRIVATE "${PROJECT_SOURCE_DIR}/src/host")
    target_link_libraries(contextpies_pieinvoke_test PRIVATE Qt6::Quick Qt6::Qml Qt6::Test)
    add_test(NAME tick-tock-context-pies.host.pieinvoke COMMAND contextpies_pieinvoke_test ${_qml_dirs})
    set_tests_properties(tick-tock-context-pies.host.pieinvoke PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;XDG_CONFIG_HOME=${CMAKE_CURRENT_BINARY_DIR}/pieinvoke-config")
endif()

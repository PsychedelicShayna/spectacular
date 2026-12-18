include_directories(${PROJECT_SOURCE_DIR}/src)

SET(FILENAME_TEST_SRCS
    FilenameTest.cpp
    ../src/ShortcutActions.cpp
    ../src/ExportManager.cpp
    ../src/Platforms/ImagePlatform.cpp
    ../src/Platforms/VideoPlatform.cpp
)

ecm_qt_declare_logging_category(FILENAME_TEST_SRCS
    HEADER spectacle_debug.h
    IDENTIFIER SPECTACLE_LOG
    CATEGORY_NAME spectacle
    DESCRIPTION "spectacle (general)"
    EXPORT SPECTACLE
)

kconfig_add_kcfg_files(FILENAME_TEST_SRCS GENERATE_MOC ${PROJECT_SOURCE_DIR}/src/Gui/SettingsDialog/settings.kcfgc)

ecm_add_test(
    ${FILENAME_TEST_SRCS}
    TEST_NAME "filename_test"
    LINK_LIBRARIES  Qt::Test
        Qt::PrintSupport Qt::Qml KF6::I18n KF6::ConfigCore KF6::GlobalAccel KF6::KIOCore KF6::WindowSystem KF6::XmlGui KF6::GuiAddons KF6::PrisonScanner
)

ecm_add_test(
    DocumentSessionTest.cpp
    ../src/DocumentSession.cpp
    TEST_NAME "document_session_test"
    LINK_LIBRARIES Qt::Test Kollage
)

ecm_add_test(
    CaptureScopeTest.cpp
    ../src/Gui/CaptureScope.cpp
    TEST_NAME "capture_scope_test"
    LINK_LIBRARIES Qt::Test
)

ecm_add_test(
    ImagePlacementTest.cpp
    ../src/ImagePlacement.cpp
    TEST_NAME "image_placement_test"
    LINK_LIBRARIES Qt::Test Qt::Gui
)

ecm_add_test(
    AnnotationToolsTest.cpp
    TEST_NAME "annotation_tools_test"
    LINK_LIBRARIES Qt::Test Qt::Qml Qt::Quick KF6::I18n KF6::I18nQml Kollage
)
target_compile_definitions(annotation_tools_test PRIVATE ANNOTATION_TOOLS_QML="${PROJECT_SOURCE_DIR}/src/Gui/AnnotationTools.qml")

ecm_add_test(
    KWinImageTest.cpp
    ../src/Platforms/KWinImage.cpp
    TEST_NAME "kwin_image_test"
    LINK_LIBRARIES Qt::Test Qt::Gui
)

# Migration names files with the real ExportManager::formattedFilename, so it is linked in.
set(HISTORY_STORE_TEST_SRCS
    HistoryStoreTest.cpp
    ../src/HistoryStore.cpp
    ../src/ShortcutActions.cpp
    ../src/ExportManager.cpp
    ../src/Platforms/ImagePlatform.cpp
    ../src/Platforms/VideoPlatform.cpp
)
ecm_qt_declare_logging_category(HISTORY_STORE_TEST_SRCS
    HEADER spectacle_debug.h
    IDENTIFIER SPECTACLE_LOG
    CATEGORY_NAME spectacle
    DESCRIPTION "spectacle (general)"
    EXPORT SPECTACLE
)
kconfig_add_kcfg_files(HISTORY_STORE_TEST_SRCS GENERATE_MOC ${PROJECT_SOURCE_DIR}/src/Gui/SettingsDialog/settings.kcfgc)
ecm_add_test(
    ${HISTORY_STORE_TEST_SRCS}
    TEST_NAME "history_store_test"
    LINK_LIBRARIES Qt::Test
        Qt::PrintSupport Qt::Qml KF6::I18n KF6::ConfigCore KF6::ConfigGui KF6::GlobalAccel KF6::KIOCore KF6::WindowSystem KF6::XmlGui KF6::GuiAddons KF6::PrisonScanner
)

set(EXPORT_HOOKS_TEST_SRCS
    ExportHooksTest.cpp
    ../src/ExportHooks.cpp
)
kconfig_add_kcfg_files(EXPORT_HOOKS_TEST_SRCS GENERATE_MOC ${PROJECT_SOURCE_DIR}/src/Gui/SettingsDialog/settings.kcfgc)
ecm_add_test(
    ${EXPORT_HOOKS_TEST_SRCS}
    TEST_NAME "export_hooks_test"
    LINK_LIBRARIES Qt::Test Qt::Gui Qt::Qml KF6::I18n KF6::ConfigCore KF6::ConfigGui
)

# Drives the real binary on a private i3 display named by SPECTACULAR_TEST_DISPLAY; skipped without one.
find_package(Python3 COMPONENTS Interpreter)
if (Python3_Interpreter_FOUND)
    add_test(NAME capture_return_test COMMAND Python3::Interpreter ${CMAKE_CURRENT_SOURCE_DIR}/CaptureReturnTest.py $<TARGET_FILE:spectacular>)
    set_tests_properties(capture_return_test PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 120)
endif()

# Starts the built spectacular on an image under the offscreen platform and fails on any QML
# warning or error, a crash, or a missing editor. The generic plugin from the same source is
# loaded into the binary to tell when the editor shows the image and to close the window.
if(BUILD_TESTING)
    find_program(DBUS_RUN_SESSION dbus-run-session)
    if(NOT DBUS_RUN_SESSION)
        message(FATAL_ERROR "dbus-run-session (from dbus) is needed for the startup test")
    endif()
    # Multi-config generators build one plugin per configuration; Qt looks for it in
    # <plugin path>/generic, so the configuration goes in the plugin path, not below generic.
    set(STARTUP_SMOKE_PLUGIN_DIR ${CMAKE_CURRENT_BINARY_DIR}/startup-smoke-plugins/$<CONFIG>)
    file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/StartupSmokePlugin.json "{ \"Keys\": [ \"startupsmoke\" ] }\n")

    add_library(startup_smoke_plugin MODULE StartupSmokeTest.cpp)
    target_compile_definitions(startup_smoke_plugin PRIVATE STARTUP_SMOKE_PLUGIN)
    target_include_directories(startup_smoke_plugin PRIVATE ${CMAKE_CURRENT_BINARY_DIR})
    target_link_libraries(startup_smoke_plugin PRIVATE Qt::Gui Qt::Qml Qt::Quick)
    set_target_properties(startup_smoke_plugin PROPERTIES LIBRARY_OUTPUT_DIRECTORY ${STARTUP_SMOKE_PLUGIN_DIR}/generic)

    # The test starts the private session bus itself, inside its isolated environment.
    add_executable(startup_smoke_test StartupSmokeTest.cpp)
    target_compile_definitions(startup_smoke_test PRIVATE
        SPECTACULAR_BINARY="$<TARGET_FILE:spectacular>"
        DBUS_RUN_SESSION="${DBUS_RUN_SESSION}"
        STARTUP_SMOKE_PLUGIN_DIR="${STARTUP_SMOKE_PLUGIN_DIR}")
    target_link_libraries(startup_smoke_test PRIVATE Qt::Test Qt::Gui)
    add_dependencies(startup_smoke_test spectacular startup_smoke_plugin)
    add_test(NAME startup_smoke_test COMMAND startup_smoke_test)
endif()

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

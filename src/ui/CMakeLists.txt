# Koma-San — Qt Quick application (X-sheet workspace).
#
# Requires a real Qt 6 development installation. The core library is Qt-free and
# is linked without Qt headers (ADR-0011); everything Qt lives in this directory.
find_package(Qt6 REQUIRED COMPONENTS Core Gui Quick QuickControls2)

qt_standard_project_setup()

qt_add_executable(koma_xsheet
    qml/main.cpp
    qml/controller.cpp
    qml/controller.h
    qml/canvas_controller.cpp
    qml/canvas_controller.h
    qml/canvas_item.cpp
    qml/canvas_item.h
    qml/canvas_input_area.cpp
    qml/canvas_input_area.h
    qml/brush_preview.cpp
    qml/brush_preview.h
    qml/pointer_state.cpp
    qml/pointer_state.h
    qml/latency.cpp
    qml/latency.h
    qml/thumbnail_provider.cpp
    qml/thumbnail_provider.h
    qml/workspace_bridge.cpp
    qml/workspace_bridge.h
    qml/session_log.cpp
    qml/session_log.h
)

# The build's identity, compiled in: the crash report names the package it is about.
# A commit hash alone is not enough (the same commit rebuilt is a different binary),
# so the compile date joins it. Falls back to "unknown" when git is not present in the
# build context, which is normal for a package built from an exported tree.
set(KOMA_BUILD_ID "unknown")
find_package(Git QUIET)
if(GIT_FOUND)
    execute_process(
        COMMAND ${GIT_EXECUTABLE} rev-parse --short=9 HEAD
        WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
        OUTPUT_VARIABLE KOMA_GIT_SHA
        OUTPUT_STRIP_TRAILING_WHITESPACE
        ERROR_QUIET)
    if(KOMA_GIT_SHA)
        set(KOMA_BUILD_ID ${KOMA_GIT_SHA})
    endif()
endif()

target_include_directories(koma_xsheet PRIVATE qml)
target_compile_definitions(koma_xsheet PRIVATE KOMA_BUILD_ID="${KOMA_BUILD_ID}")
message(STATUS "Koma-San build id: ${KOMA_BUILD_ID}")
target_link_libraries(koma_xsheet PRIVATE
    koma_anim_xsheet
    koma_core
    Qt6::Core Qt6::Gui Qt6::Quick Qt6::QuickControls2
)

qt_add_resources(koma_xsheet "xsheet_qml"
    PREFIX "/"
    BASE qml
    FILES
        qml/XSheetView.qml
        qml/IllustrationWindow.qml
        qml/LayerPanel.qml
        qml/BrushStudio.qml
        qml/InputInspector.qml
        qml/AppShell.qml
        qml/ProjectBrowser.qml
        qml/NewProjectView.qml
        qml/ToolRail.qml
        qml/BrushMenu.qml
        qml/ToolIcon.qml
        qml/UiButton.qml
        qml/UiField.qml
        qml/UiCombo.qml
        qml/UiSlider.qml
        qml/Theme.js
        qml/Koma/Controls/KomaButton.qml
        qml/Koma/Controls/KomaIconButton.qml
        qml/Koma/Controls/KomaSegmented.qml
        qml/Koma/Controls/KomaField.qml
        qml/Koma/Controls/KomaSlider.qml
        qml/Koma/Controls/KomaValueChip.qml
        qml/Koma/Controls/KomaRow.qml
)

# The typeface ships with the application: a drawing tool that renders its own
# interface in whatever the device happens to call sans-serif is not a designed
# product. Inter, SIL OFL 1.1 (LICENSES/Inter-OFL.txt).
qt_add_resources(koma_xsheet "xsheet_fonts"
    PREFIX "/fonts"
    BASE assets/fonts
    FILES
        assets/fonts/Inter-Regular.ttf
        assets/fonts/Inter-Medium.ttf
        assets/fonts/Inter-SemiBold.ttf
        assets/fonts/Inter-Bold.ttf
)

set_target_properties(koma_xsheet PROPERTIES
    WIN32_EXECUTABLE TRUE
    MACOSX_BUNDLE TRUE
)

# --- Android ---------------------------------------------------------------
#
# Same C++, same QML, same CMake targets. The package skeleton lives in
# `android/` and CI runs a real Gradle build against it (see
# docs/architecture/24-android-build.md). Nothing here changes behaviour on the
# desktop, and no APK is produced by the host build.
if(ANDROID)
    set_property(TARGET koma_xsheet PROPERTY QT_ANDROID_PACKAGE_SOURCE_DIR
        "${CMAKE_CURRENT_SOURCE_DIR}/../../android")
    set_property(TARGET koma_xsheet PROPERTY QT_ANDROID_PACKAGE_NAME "org.komasan.app")
    set_property(TARGET koma_xsheet PROPERTY QT_ANDROID_VERSION_CODE 1)
    set_property(TARGET koma_xsheet PROPERTY QT_ANDROID_VERSION_NAME "0.1")
    set_property(TARGET koma_xsheet PROPERTY QT_ANDROID_MIN_SDK_VERSION 28)
    set_property(TARGET koma_xsheet PROPERTY QT_ANDROID_TARGET_SDK_VERSION 34)
    if(NOT ANDROID_ABI)
        set(ANDROID_ABI arm64-v8a)
    endif()
endif()

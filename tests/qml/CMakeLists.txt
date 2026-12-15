# Qt Quick integration tests: the bridge and the QML run in a real Qt runtime.
find_package(Qt6 REQUIRED COMPONENTS Test)
qt_standard_project_setup()

qt_add_executable(controller_test controller_test.cpp ../../src/ui/qml/controller.cpp)
target_include_directories(controller_test PRIVATE ../../src/ui/qml)
# Gui because the sheet controller now knows the canvas controller's document,
# which carries a QImage in its interface.
target_link_libraries(controller_test PRIVATE
    koma_core koma_anim_xsheet Qt6::Core Qt6::Gui Qt6::Test)
add_test(NAME controller_test COMMAND controller_test)
set_tests_properties(controller_test PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software")

qt_add_executable(view_test view_test.cpp ../../src/ui/qml/controller.cpp)
target_include_directories(view_test PRIVATE ../../src/ui/qml)
target_link_libraries(view_test PRIVATE
    koma_core koma_anim_xsheet Qt6::Core Qt6::Gui Qt6::Quick Qt6::QuickControls2 Qt6::Test)
# The sheet is built out of the design system, so the sheet's own components come
# with it: a file that uses UiButton without shipping it is "not a type" at load.
qt_add_resources(view_test "view_test_qml"
    PREFIX "/"
    BASE ../../src/ui/qml
    FILES ../../src/ui/qml/XSheetView.qml
          ../../src/ui/qml/UiButton.qml
          ../../src/ui/qml/UiField.qml
          ../../src/ui/qml/UiCombo.qml
          ../../src/ui/qml/UiSlider.qml
          ../../src/ui/qml/ToolIcon.qml)
add_test(NAME view_test COMMAND view_test)
set_tests_properties(view_test PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software")

# --- canvas workspace tests ------------------------------------------------
#
# Every one of these loads the real IllustrationWindow.qml in a real Qt Quick
# window and drives it with real events. They share the same sources and the same
# QML so a change to the window cannot pass one test and break another silently.
set(KOMA_CANVAS_SOURCES
    ../../src/ui/qml/canvas_controller.cpp
    ../../src/ui/qml/canvas_item.cpp
    ../../src/ui/qml/canvas_input_area.cpp
    ../../src/ui/qml/brush_preview.cpp
    ../../src/ui/qml/pointer_state.cpp
    ../../src/ui/qml/latency.cpp)

set(KOMA_CANVAS_QML
    ../../src/ui/qml/IllustrationWindow.qml
    ../../src/ui/qml/LayerPanel.qml
    ../../src/ui/qml/BrushStudio.qml
    ../../src/ui/qml/InputInspector.qml
    ../../src/ui/qml/ToolRail.qml
    ../../src/ui/qml/BrushMenu.qml
    ../../src/ui/qml/ToolIcon.qml
    ../../src/ui/qml/UiButton.qml
    ../../src/ui/qml/UiField.qml
    ../../src/ui/qml/UiCombo.qml
    ../../src/ui/qml/UiSlider.qml
    ../../src/ui/qml/AppShell.qml
    ../../src/ui/qml/ProjectBrowser.qml
    ../../src/ui/qml/NewProjectView.qml
    ../../src/ui/qml/Theme.js
    ../../src/ui/qml/Koma/Controls/KomaButton.qml
    ../../src/ui/qml/Koma/Controls/KomaIconButton.qml
    ../../src/ui/qml/Koma/Controls/KomaSegmented.qml
    ../../src/ui/qml/Koma/Controls/KomaField.qml
    ../../src/ui/qml/Koma/Controls/KomaSlider.qml
    ../../src/ui/qml/Koma/Controls/KomaValueChip.qml
    ../../src/ui/qml/Koma/Controls/KomaRow.qml)

function(add_canvas_test name source)
    qt_add_executable(${name} ${source} ${KOMA_CANVAS_SOURCES})
    target_include_directories(${name} PRIVATE ../../src/ui/qml)
    target_link_libraries(${name} PRIVATE
        koma_core koma_anim_xsheet
        Qt6::Core Qt6::Gui Qt6::Quick Qt6::QuickControls2 Qt6::Test)
    qt_add_resources(${name} "${name}_qml"
        PREFIX "/"
        BASE ../../src/ui/qml
        FILES ${KOMA_CANVAS_QML})
    add_test(NAME ${name} COMMAND ${name})
    set_tests_properties(${name} PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software")
endfunction()

# The drawing workspace, the layer panel and the shared document, driven by real
# mouse events.
add_canvas_test(canvas_ui_test canvas_test.cpp)

# Is the touch reaching the control the artist aimed at? A real finger touch on
# every header control, a structural audit of what lies on top of each control's
# centre, the canvas drawing from a touch, a panel swallowing the touch it covers,
# and two fingers zooming without leaving a mark. This is the regression test for
# the window-wide event filter that made the interface untouchable while it looked
# perfectly fine (docs 30).
qt_add_executable(touch_ui_test touch_test.cpp
    ${KOMA_CANVAS_SOURCES}
    ../../src/ui/qml/controller.cpp
    ../../src/ui/qml/thumbnail_provider.cpp
    ../../src/ui/qml/workspace_bridge.cpp)
target_include_directories(touch_ui_test PRIVATE ../../src/ui/qml)
target_link_libraries(touch_ui_test PRIVATE
    koma_core koma_anim_xsheet Qt6::Core Qt6::Gui Qt6::Quick Qt6::QuickControls2 Qt6::Test)
qt_add_resources(touch_ui_test "touch_ui_test_qml"
    PREFIX "/"
    BASE ../../src/ui/qml
    FILES ${KOMA_CANVAS_QML} ../../src/ui/qml/XSheetView.qml)
add_test(NAME touch_ui_test COMMAND touch_ui_test)
set_tests_properties(touch_ui_test PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software")

# The doors a touch or a binding can knock on, opened with what a person cannot
# produce: NaN, infinities, indices past both ends of every table. Written after the
# tablet died while the size and opacity dials were being dragged.
add_canvas_test(crash_audit_test crash_audit_test.cpp)

# P1: stylus pressure/tilt/rotation/identity, finger drawing, palm rejection, the
# eraser end, and the two timing numbers recorded separately.
add_canvas_test(canvas_input_test input_test.cpp)

# P3: vector layers, vector strokes that display, selection, move/scale/rotate,
# vector erasing, undo/redo and save/reopen - all through the running window.
add_canvas_test(vector_ui_test vector_ui_test.cpp)

# P4/P5: paint cost, partial repaint correctness, sustained drawing, cache memory
# and latency, measured in the running item.
add_canvas_test(canvas_perf_test canvas_perf_test.cpp)

# The animation ↔ artwork workflow (docs 22): open a drawing from its exposure,
# previews in the sheet, dirty-state protection, drawing copy/renumber, and the
# whole workflow end to end — all in a real window, with real events.
qt_add_executable(workflow_ui_test workflow_test.cpp
    ${KOMA_CANVAS_SOURCES}
    ../../src/ui/qml/controller.cpp
    ../../src/ui/qml/thumbnail_provider.cpp
    ../../src/ui/qml/workspace_bridge.cpp)
target_include_directories(workflow_ui_test PRIVATE ../../src/ui/qml)
target_link_libraries(workflow_ui_test PRIVATE
    koma_core koma_anim_xsheet Qt6::Core Qt6::Gui Qt6::Quick Qt6::QuickControls2 Qt6::Test)
qt_add_resources(workflow_ui_test "workflow_ui_test_qml"
    PREFIX "/"
    BASE ../../src/ui/qml
    FILES ${KOMA_CANVAS_QML} ../../src/ui/qml/XSheetView.qml)
add_test(NAME workflow_ui_test COMMAND workflow_ui_test)
set_tests_properties(workflow_ui_test PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software")

# Animate drawing, exposure refusal and playback (docs/design/07 D-3, D-7, D-8):
# the first stroke creates the drawing and its artwork as one edit, extending onto
# an occupied frame is refused without changing anything, and the compact bar's
# play/pause/pre/next drive the shared sheet.
qt_add_executable(animate_draw_test animate_draw_test.cpp
    ${KOMA_CANVAS_SOURCES}
    ../../src/ui/qml/controller.cpp
    ../../src/ui/qml/thumbnail_provider.cpp
    ../../src/ui/qml/workspace_bridge.cpp)
target_include_directories(animate_draw_test PRIVATE ../../src/ui/qml)
target_link_libraries(animate_draw_test PRIVATE
    koma_core koma_anim_xsheet Qt6::Core Qt6::Gui Qt6::Quick Qt6::QuickControls2 Qt6::Test)
qt_add_resources(animate_draw_test "animate_draw_test_qml"
    PREFIX "/"
    BASE ../../src/ui/qml
    FILES ${KOMA_CANVAS_QML} ../../src/ui/qml/XSheetView.qml)
add_test(NAME animate_draw_test COMMAND animate_draw_test)
set_tests_properties(animate_draw_test PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software")

# The application shell: the menu bar, the project browser, New Project for all
# three project types, the scrollable tool rail, the hold-and-drag size and opacity
# dials, the brush menu and the brush name. It compiles the sheet controller because
# creating an animation project has to produce a real X-sheet.
qt_add_executable(shell_test shell_test.cpp
    ${KOMA_CANVAS_SOURCES}
    ../../src/ui/qml/controller.cpp
    ../../src/ui/qml/thumbnail_provider.cpp
    ../../src/ui/qml/workspace_bridge.cpp)
target_include_directories(shell_test PRIVATE ../../src/ui/qml)
target_link_libraries(shell_test PRIVATE
    koma_core koma_anim_xsheet Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick
    Qt6::QuickControls2 Qt6::Test)
qt_add_resources(shell_test "shell_test_qml"
    PREFIX "/"
    BASE ../../src/ui/qml
    FILES ${KOMA_CANVAS_QML} ../../src/ui/qml/XSheetView.qml)
add_test(NAME shell_test COMMAND shell_test)
set_tests_properties(shell_test PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software")

# The X-sheet scrolling benchmark (docs 23 §A2): a 1,200-row, 3-column sheet and a
# 4-column sheet in the *real* QML view, scrolled the way the flickable scrolls.
# It measures the model step, a forced frame, preview renders per step and the two
# caches' memory — host numbers, offscreen, no device claim.
qt_add_executable(sheet_perf_test sheet_perf_test.cpp
    ${KOMA_CANVAS_SOURCES}
    ../../src/ui/qml/controller.cpp
    ../../src/ui/qml/thumbnail_provider.cpp
    ../../src/ui/qml/workspace_bridge.cpp)
target_include_directories(sheet_perf_test PRIVATE ../../src/ui/qml)
target_link_libraries(sheet_perf_test PRIVATE
    koma_core koma_anim_xsheet Qt6::Core Qt6::Gui Qt6::Quick Qt6::QuickControls2 Qt6::Test)
qt_add_resources(sheet_perf_test "sheet_perf_test_qml"
    PREFIX "/"
    BASE ../../src/ui/qml
    FILES ${KOMA_CANVAS_QML} ../../src/ui/qml/XSheetView.qml)
add_test(NAME sheet_perf_test COMMAND sheet_perf_test)
set_tests_properties(sheet_perf_test PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software")

# Workspace integration (docs 21): the canvas, the storyboard page manager and
# the X-sheet in one window, on one document, with one undo stack. This target is
# the only one that also compiles the sheet controller, because it is the only
# test where both workspaces run at once.
qt_add_executable(workspace_test workspace_test.cpp
    ${KOMA_CANVAS_SOURCES}
    ../../src/ui/qml/controller.cpp
    ../../src/ui/qml/thumbnail_provider.cpp
    ../../src/ui/qml/workspace_bridge.cpp)
target_include_directories(workspace_test PRIVATE ../../src/ui/qml)
target_link_libraries(workspace_test PRIVATE
    koma_core koma_anim_xsheet Qt6::Core Qt6::Gui Qt6::Quick Qt6::QuickControls2 Qt6::Test)
qt_add_resources(workspace_test "workspace_test_qml"
    PREFIX "/"
    BASE ../../src/ui/qml
    FILES ${KOMA_CANVAS_QML} ../../src/ui/qml/XSheetView.qml)
add_test(NAME workspace_test COMMAND workspace_test)
set_tests_properties(workspace_test PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software")

# --- the component library ---------------------------------------------------
#
# The design system is QML the application and the tests load from the same
# resource. This target instantiates every control and asserts the promises the
# design system makes about its metrics, its numbers and its signals. A component
# that stops loading fails here instead of failing in whichever screen used it.
qt_add_executable(design_ui_test design_ui_test.cpp)
target_include_directories(design_ui_test PRIVATE ../../src/ui/qml)
target_link_libraries(design_ui_test PRIVATE
    Qt6::Core Qt6::Gui Qt6::Quick Qt6::QuickControls2 Qt6::Test)
qt_add_resources(design_ui_test "design_ui_test_qml"
    PREFIX "/"
    BASE ../../src/ui/qml
    FILES
        ../../src/ui/qml/Theme.js
        ../../src/ui/qml/Koma/Controls/KomaButton.qml
        ../../src/ui/qml/Koma/Controls/KomaIconButton.qml
        ../../src/ui/qml/Koma/Controls/KomaSegmented.qml
        ../../src/ui/qml/Koma/Controls/KomaField.qml
        ../../src/ui/qml/Koma/Controls/KomaSlider.qml
        ../../src/ui/qml/Koma/Controls/KomaValueChip.qml
        ../../src/ui/qml/Koma/Controls/KomaRow.qml)
add_test(NAME design_ui_test COMMAND design_ui_test)
set_tests_properties(design_ui_test PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software")

# The approved interface, exercised as an application: the rail's two vertical
# scales, the X-sheet showing the actual drawing on paper (with holds, blanks and
# the selection's relationship to the artwork), the Pages grid with real previews
# and a working action bar, one template asset linked from every page, and the New
# project settings reaching the document and surviving a save/reopen.
# The interface itself, rendered at the tablet's size, one PNG per screen. These
# images are how the shipped window is compared with the approved mockups — by
# looking at it, not by describing it.
qt_add_executable(ui_shot_test ui_shot_test.cpp
    ${KOMA_CANVAS_SOURCES}
    ../../src/ui/qml/controller.cpp
    ../../src/ui/qml/thumbnail_provider.cpp
    ../../src/ui/qml/workspace_bridge.cpp)
target_include_directories(ui_shot_test PRIVATE ../../src/ui/qml)
target_link_libraries(ui_shot_test PRIVATE
    koma_core koma_anim_xsheet Qt6::Core Qt6::Gui Qt6::Quick Qt6::QuickControls2 Qt6::Test)
qt_add_resources(ui_shot_test "ui_shot_test_qml"
    PREFIX "/"
    BASE ../../src/ui/qml
    FILES ${KOMA_CANVAS_QML} ../../src/ui/qml/XSheetView.qml)
add_test(NAME ui_shot_test COMMAND ui_shot_test)
set_tests_properties(ui_shot_test PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software")

qt_add_executable(approved_ui_test approved_ui_test.cpp
    ${KOMA_CANVAS_SOURCES}
    ../../src/ui/qml/controller.cpp
    ../../src/ui/qml/thumbnail_provider.cpp
    ../../src/ui/qml/workspace_bridge.cpp)
target_include_directories(approved_ui_test PRIVATE ../../src/ui/qml)
target_link_libraries(approved_ui_test PRIVATE
    koma_core koma_anim_xsheet Qt6::Core Qt6::Gui Qt6::Quick Qt6::QuickControls2 Qt6::Test)
qt_add_resources(approved_ui_test "approved_ui_test_qml"
    PREFIX "/"
    BASE ../../src/ui/qml
    FILES ${KOMA_CANVAS_QML} ../../src/ui/qml/XSheetView.qml)
add_test(NAME approved_ui_test COMMAND approved_ui_test)
set_tests_properties(approved_ui_test PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software")

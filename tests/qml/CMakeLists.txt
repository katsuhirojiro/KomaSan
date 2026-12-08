# Qt Quick integration tests: the bridge and the QML run in a real Qt runtime.
find_package(Qt6 REQUIRED COMPONENTS Test)
qt_standard_project_setup()

qt_add_executable(controller_test controller_test.cpp ../../src/ui/qml/controller.cpp)
target_include_directories(controller_test PRIVATE ../../src/ui/qml)
target_link_libraries(controller_test PRIVATE koma_anim_xsheet Qt6::Core Qt6::Test)
add_test(NAME controller_test COMMAND controller_test)
set_tests_properties(controller_test PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software")

qt_add_executable(view_test view_test.cpp ../../src/ui/qml/controller.cpp)
target_include_directories(view_test PRIVATE ../../src/ui/qml)
target_link_libraries(view_test PRIVATE
    koma_anim_xsheet Qt6::Core Qt6::Gui Qt6::Quick Qt6::QuickControls2 Qt6::Test)
qt_add_resources(view_test "view_test_qml"
    PREFIX "/"
    BASE ../../src/ui/qml
    FILES ../../src/ui/qml/XSheetView.qml)
add_test(NAME view_test COMMAND view_test)
set_tests_properties(view_test PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software")

# Canvas foundation: the drawing workspace, the layer panel and the shared
# document, driven by real mouse events in a real Qt Quick window.
qt_add_executable(canvas_ui_test
    canvas_test.cpp
    ../../src/ui/qml/canvas_controller.cpp
    ../../src/ui/qml/canvas_item.cpp)
target_include_directories(canvas_ui_test PRIVATE ../../src/ui/qml)
target_link_libraries(canvas_ui_test PRIVATE
    koma_core Qt6::Core Qt6::Gui Qt6::Quick Qt6::QuickControls2 Qt6::Test)
qt_add_resources(canvas_ui_test "canvas_ui_test_qml"
    PREFIX "/"
    BASE ../../src/ui/qml
    FILES
        ../../src/ui/qml/IllustrationWindow.qml
        ../../src/ui/qml/LayerPanel.qml)
add_test(NAME canvas_ui_test COMMAND canvas_ui_test)
set_tests_properties(canvas_ui_test PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software")

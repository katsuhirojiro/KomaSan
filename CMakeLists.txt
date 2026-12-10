# Koma-San — build.
#
# The Qt-free core always builds. The Qt Quick application and its runtime tests
# build when a real Qt 6 development installation is available (configure prints
# which mode it is in). See docs/architecture/02-stack.md and 17.
cmake_minimum_required(VERSION 3.25)
project(KomaSan LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    # Optimised with debug info: measurements taken on a Debug build are not
    # measurements (first registry benchmark was 4x off until this changed).
    set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()

option(KOMA_BUILD_TESTS "Build the Qt-free unit tests" ON)

add_library(koma_anim_xsheet STATIC
    src/core/animation/xsheet/model.cpp
    src/core/animation/xsheet/history.cpp
    src/core/animation/xsheet/ops.cpp
    src/core/animation/xsheet/clipboard.cpp
    src/core/animation/xsheet/playback.cpp
    src/core/animation/xsheet/onion_skin.cpp
    src/core/animation/xsheet/view.cpp
    src/core/animation/xsheet/sheet_engine.cpp
    src/core/animation/xsheet/serialise.cpp
)

target_include_directories(koma_anim_xsheet PUBLIC src/core/animation/xsheet)
target_compile_features(koma_anim_xsheet PUBLIC cxx_std_20)

if(MSVC)
    target_compile_options(koma_anim_xsheet PRIVATE /W4)
else()
    target_compile_options(koma_anim_xsheet PRIVATE -Wall -Wextra -Wpedantic)
endif()

# Shared document foundation + drawing pipeline (docs 18). Qt-free like the
# rest of the core: geometry, document, raster/vector artwork, the container and
# the input-to-pixels stroke pipeline.
add_library(koma_core STATIC
    src/core/geom/curve.cpp
    src/core/doc/image.cpp
    src/core/doc/vector.cpp
    src/core/doc/document.cpp
    src/core/doc/history.cpp
    src/core/doc/sheet_history.cpp
    src/core/doc/koma_file.cpp
    src/core/doc/recovery.cpp
    src/core/doc/layer_ops.cpp
    src/core/doc/vector_ops.cpp
    src/core/doc/animation_ops.cpp
    src/core/canvas/camera.cpp
    src/core/canvas/tile_cache.cpp
    src/core/canvas/compositor.cpp
    src/core/canvas/renderer.cpp
    src/core/canvas/vector_render.cpp
    src/core/canvas/thumbnail.cpp
    src/core/paint/tools.cpp
    src/core/paint/sampler.cpp
    src/core/paint/stabilise.cpp
    src/core/paint/predict.cpp
    src/core/paint/stroke.cpp
    src/core/paint/rasteriser.cpp
    src/core/paint/live_stroke.cpp
    src/core/paint/shape_tool.cpp
)
target_include_directories(koma_core PUBLIC src/core)
target_compile_features(koma_core PUBLIC cxx_std_20)
# The document owns the X-sheet as a typed scene (docs 21), so it uses the
# exposure model, its validation and its section encoder. The dependency points
# one way only: the sheet knows nothing about documents, pages or artwork.
target_link_libraries(koma_core PUBLIC koma_anim_xsheet)
if(MSVC)
    target_compile_options(koma_core PRIVATE /W4)
else()
    target_compile_options(koma_core PRIVATE -Wall -Wextra -Wpedantic)
endif()

# The core must never depend on Qt or on a GUI toolkit (ADR-0011): it never
# links Qt. The Qt application lives in src/ui and is built
# only when a real Qt 6 development installation is present.
option(KOMA_WITH_QT "Build the Qt Quick application" ON)
option(KOMA_WITH_QT_TESTS "Build the QML/bridge runtime tests (needs Qt Test)" ON)

# The application needs Qt Quick; the tests additionally need Qt Test, which an
# Android installation does not ship. Asking for both at once would silently
# disable the *application* on Android, which is exactly what the Android build job
# must not do.
find_package(Qt6 QUIET COMPONENTS Core Gui Quick QuickControls2)
if(KOMA_WITH_QT AND Qt6_FOUND)
    set(KOMA_QT_AVAILABLE ON)
    message(STATUS "Qt ${Qt6_VERSION} found: building the Qt Quick application")
    if(KOMA_WITH_QT_TESTS)
        find_package(Qt6 QUIET COMPONENTS Test)
        if(Qt6Test_FOUND)
            set(KOMA_QT_TESTS_AVAILABLE ON)
        else()
            message(STATUS "Qt Test not available: the QML/bridge runtime tests are skipped")
        endif()
    endif()
elseif(KOMA_WITH_QT)
    message(STATUS
        "No Qt 6 development installation found: the Qt application and the "
        "QML/bridge tests are skipped (the Qt-free core still builds).")
endif()

if(KOMA_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests/unit)
endif()

if(KOMA_QT_AVAILABLE)
    add_subdirectory(src/ui)
    if(KOMA_BUILD_TESTS AND KOMA_QT_TESTS_AVAILABLE)
        add_subdirectory(tests/qml)
    endif()
endif()

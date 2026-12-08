# Koma-San — build bootstrap (core only, Qt-free).
#
# This file deliberately builds only the Qt-free core and its unit tests. The
# Qt 6 / Qt Quick application target is added once gate G0 (licence decision)
# and the Android toolchain are in place; see docs/architecture/02-stack.md.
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

# The core must never depend on Qt or on a GUI toolkit (ADR-0011).
find_package(Qt6 QUIET COMPONENTS Core)
if(Qt6_FOUND)
    message(WARNING
        "Qt6 was found on this machine. koma_anim_xsheet must not link Qt; "
        "no Qt target is linked here by design.")
endif()

if(KOMA_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests/unit)
endif()

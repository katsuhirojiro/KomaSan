# Qt-free unit tests.
add_executable(xsheet_engine_test xsheet_engine_test.cpp)
target_link_libraries(xsheet_engine_test PRIVATE koma_anim_xsheet)

if(NOT MSVC)
    target_compile_options(xsheet_engine_test PRIVATE -Wall -Wextra)
endif()

target_compile_definitions(xsheet_engine_test PRIVATE
    KOMA_PARITY_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../data/parity")

add_test(NAME xsheet_engine_test COMMAND xsheet_engine_test)

# Document foundation and drawing pipeline (docs 18). Qt-free.
add_executable(paint_test paint_test.cpp)
target_link_libraries(paint_test PRIVATE koma_core)
if(NOT MSVC)
    target_compile_options(paint_test PRIVATE -Wall -Wextra)
endif()
add_test(NAME paint_test COMMAND paint_test)

# Canvas foundation: camera, tile cache, compositing, layer operations, undo.
add_executable(canvas_test canvas_test.cpp)
target_link_libraries(canvas_test PRIVATE koma_core)
if(NOT MSVC)
    target_compile_options(canvas_test PRIVATE -Wall -Wextra -Wpedantic)
endif()
add_test(NAME canvas_test COMMAND canvas_test)

# Shared document and workspace integration (gate G1-G5, G7 core numbers):
# the X-sheet owned by the document, the storyboard workflow, one history across
# drawing and animation, and persistence with its rejections. Qt-free.
add_executable(integration_test integration_test.cpp)
target_link_libraries(integration_test PRIVATE koma_core)
if(NOT MSVC)
    target_compile_options(integration_test PRIVATE -Wall -Wextra -Wpedantic)
endif()
add_test(NAME integration_test COMMAND integration_test)

# Animation ↔ artwork workflow (docs 22): exposure → artwork resolution and its
# four cell states, copies and renumbering with one history entry each, dirty
# state after save/undo, thumbnail correctness/cache, and the core measurements.
# Qt-free.
add_executable(workflow_test workflow_test.cpp)
target_link_libraries(workflow_test PRIVATE koma_core)
if(NOT MSVC)
    target_compile_options(workflow_test PRIVATE -Wall -Wextra -Wpedantic)
endif()
add_test(NAME workflow_test COMMAND workflow_test)

# Benchmark harness (not a test: it prints host numbers, it does not assert).
add_executable(xsheet_bench ../../tools/bench/xsheet_bench.cpp)
target_link_libraries(xsheet_bench PRIVATE koma_anim_xsheet)
target_compile_options(xsheet_bench PRIVATE $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-O2>)

# Drawing pipeline bench (prints host numbers; it does not assert).
add_executable(paint_bench ../../tools/bench/paint_bench.cpp)
target_link_libraries(paint_bench PRIVATE koma_core)
target_compile_options(paint_bench PRIVATE $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-O2>)

# Canvas rendering and memory: the same Renderer/cache the Qt item uses.
add_executable(canvas_bench ../../tools/bench/canvas_bench.cpp)
target_link_libraries(canvas_bench PRIVATE koma_core)
target_compile_options(canvas_bench PRIVATE $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-O2>)

# Registry footprint probe (measurement tool, prints only).
add_executable(registry_probe ../../tools/bench/registry_probe.cpp)
target_link_libraries(registry_probe PRIVATE koma_anim_xsheet)
target_compile_options(registry_probe PRIVATE $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-O2>)

# Crash recovery and document integrity: snapshots after committed edits, refusal of
# torn/corrupt snapshots, and the process-death round trip (docs 25).
add_executable(recovery_test recovery_test.cpp)
target_link_libraries(recovery_test PRIVATE koma_core)
if(NOT MSVC)
    target_compile_options(recovery_test PRIVATE -Wall -Wextra -Wpedantic)
endif()
add_test(NAME recovery_test COMMAND recovery_test)

# Tool differentiation as rendered output (docs 20): the same hand through every
# brush, with the design intent asserted on the pixels. Pass a path to also write a
# contact sheet PNG for a human to look at.
add_executable(tools_render_test tools_render_test.cpp)
target_link_libraries(tools_render_test PRIVATE koma_core)
if(NOT MSVC)
    target_compile_options(tools_render_test PRIVATE -Wall -Wextra -Wpedantic)
endif()
add_test(NAME tools_render_test COMMAND tools_render_test)

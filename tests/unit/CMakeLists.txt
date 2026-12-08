# Qt-free unit tests.
add_executable(xsheet_engine_test xsheet_engine_test.cpp)
target_link_libraries(xsheet_engine_test PRIVATE koma_anim_xsheet)

if(NOT MSVC)
    target_compile_options(xsheet_engine_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME xsheet_engine_test COMMAND xsheet_engine_test)

# Benchmark harness (not a test: it prints host numbers, it does not assert).
add_executable(xsheet_bench ../../tools/bench/xsheet_bench.cpp)
target_link_libraries(xsheet_bench PRIVATE koma_anim_xsheet)
target_compile_options(xsheet_bench PRIVATE $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-O2>)

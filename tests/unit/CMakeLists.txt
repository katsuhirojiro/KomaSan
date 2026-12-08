# Qt-free unit tests.
add_executable(xsheet_engine_test xsheet_engine_test.cpp)
target_link_libraries(xsheet_engine_test PRIVATE koma_anim_xsheet)

if(NOT MSVC)
    target_compile_options(xsheet_engine_test PRIVATE -Wall -Wextra)
endif()

add_test(NAME xsheet_engine_test COMMAND xsheet_engine_test)

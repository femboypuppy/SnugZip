# The window of SnugZip for Linux. usage: cmake -S . -B build && cmake --build build && ctest --test-dir build
cmake_minimum_required(VERSION 3.16)
project(SnugZip CXX)
set(CMAKE_CXX_STANDARD 17)
find_package(Qt6 REQUIRED COMPONENTS Widgets Network)

add_executable(snugzip main.cpp Preview.cpp Engine.cpp Lang.cpp Safety.cpp)
target_link_libraries(snugzip Qt6::Widgets Qt6::Network)

add_executable(engine_test ../../../../tests/linux_engine_test.cpp Engine.cpp Lang.cpp Safety.cpp)
target_include_directories(engine_test PRIVATE .)
target_link_libraries(engine_test Qt6::Core)

enable_testing()
add_test(NAME engine COMMAND engine_test)
set_tests_properties(engine PROPERTIES ENVIRONMENT "SNUGZ=${SNUGZ};LANG_FILES=${CMAKE_CURRENT_SOURCE_DIR}/../../../../packaging/Lang" TIMEOUT 120)

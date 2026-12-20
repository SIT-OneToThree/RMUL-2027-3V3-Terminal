cmake_minimum_required(VERSION 3.20)

project(rm_terminal_skeleton VERSION 0.1.0 LANGUAGES CXX)

option(RMT_BUILD_TESTS "Build terminal skeleton tests" ON)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(rmt_core
    src/health_monitor.cpp
    src/json_line.cpp
    src/model.cpp
    src/rate_limiter.cpp
    src/topic_catalog.cpp
    src/topic_router.cpp
    src/video_reassembler.cpp
)

target_include_directories(rmt_core PUBLIC include)

if(MSVC)
    target_compile_options(rmt_core PRIVATE /W4 /permissive-)
else()
    target_compile_options(rmt_core PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_executable(rm_terminal_mock src/main.cpp)
target_link_libraries(rm_terminal_mock PRIVATE rmt_core)

if(MSVC)
    target_compile_options(rm_terminal_mock PRIVATE /W4 /permissive-)
else()
    target_compile_options(rm_terminal_mock PRIVATE -Wall -Wextra -Wpedantic)
endif()

include(CTest)
if(BUILD_TESTING AND RMT_BUILD_TESTS)
    add_executable(rmt_core_tests tests/core_tests.cpp)
    target_link_libraries(rmt_core_tests PRIVATE rmt_core)
    add_test(NAME rmt_core_tests COMMAND rmt_core_tests)
endif()

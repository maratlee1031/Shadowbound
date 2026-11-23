cmake_minimum_required(VERSION 3.16)
project(SilhouetteDuel LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
  add_compile_options(/W4 /utf-8 /permissive-)
else()
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

# Game logic that does not depend on graphics. For now: the JSON reader the data is read with.
add_library(sd_core
  src/util/Json.cpp
)
target_include_directories(sd_core PUBLIC src)

enable_testing()
add_executable(core_tests tests/main.cpp tests/test_json.cpp)
target_link_libraries(core_tests PRIVATE sd_core)
target_compile_definitions(core_tests PRIVATE SD_DATA_DIR="${CMAKE_SOURCE_DIR}/data")
add_test(NAME core_tests COMMAND core_tests)

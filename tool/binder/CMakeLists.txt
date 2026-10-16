cmake_minimum_required(VERSION 3.22)
project(xev_binder)

# please have python 3.10 installed
find_package(Python 3.10 COMPONENTS Interpreter Development.Module REQUIRED)

add_subdirectory(${CMAKE_SOURCE_DIR}/ext/nanobind ${CMAKE_CURRENT_BINARY_DIR}/ext/nanobind EXCLUDE_FROM_ALL)

# main module/extension
file(GLOB SOURCE_FILES src/*.cpp)
nanobind_add_module(xev ${SOURCE_FILES})

target_include_directories(xev PRIVATE inc)
target_link_libraries(xev PRIVATE xev_core)
set_target_properties(xev PROPERTIES
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/binder"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/binder" # for windows
)

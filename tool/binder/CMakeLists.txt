cmake_minimum_required(VERSION 3.22)
project(xev_binder)

# please have python 3.12 or above installed
find_package(Python 3.12 COMPONENTS Interpreter Development.Module Development.SABIModule REQUIRED)

add_subdirectory(${CMAKE_SOURCE_DIR}/ext/nanobind ${CMAKE_CURRENT_BINARY_DIR}/ext/nanobind EXCLUDE_FROM_ALL)

# main module/extension
file(GLOB SOURCE_FILES src/*.cpp)
nanobind_add_module(xev STABLE_ABI ${SOURCE_FILES})

target_include_directories(xev PRIVATE inc)
target_link_libraries(xev PRIVATE xev_core)
set_target_properties(xev PROPERTIES
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/binder"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/binder" # for windows
)

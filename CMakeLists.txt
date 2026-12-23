cmake_minimum_required(VERSION 3.22)
project(xev LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
option(XEV_DEV "Enable development features" ON)

# find Vulkan
find_package(Vulkan REQUIRED)

# SDL3
set(SDL_VULKAN ON CACHE BOOL "Enable Vulkan in SDL" FORCE)
set(SDL_SHARED ON CACHE BOOL "Build SDL shared library" FORCE)
set(SDL_STATIC OFF CACHE BOOL "Build SDL static library" FORCE)
add_subdirectory(ext/sdl3 EXCLUDE_FROM_ALL)

# spdlog
add_subdirectory(ext/spdlog EXCLUDE_FROM_ALL)

# set output directories for libraries
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)

# include custom cmake modules
include(cmake/shader.cmake)
include(cmake/xev_app.cmake)
include(cmake/xev_tool.cmake)

# volk, glm, vma for vulkan
add_subdirectory(ext/volk EXCLUDE_FROM_ALL)
add_subdirectory(ext/glm EXCLUDE_FROM_ALL)
add_subdirectory(ext/vma EXCLUDE_FROM_ALL)

# imgui
set(IMGUI_DIR ${CMAKE_CURRENT_SOURCE_DIR}/ext/imgui)
add_library(imgui STATIC
    ${IMGUI_DIR}/imgui.cpp
    ${IMGUI_DIR}/imgui_demo.cpp
    ${IMGUI_DIR}/imgui_draw.cpp
    ${IMGUI_DIR}/imgui_tables.cpp
    ${IMGUI_DIR}/imgui_widgets.cpp
    ${IMGUI_DIR}/backends/imgui_impl_sdl3.cpp
    ${IMGUI_DIR}/backends/imgui_impl_vulkan.cpp
)
target_include_directories(imgui PUBLIC ${IMGUI_DIR} ${IMGUI_DIR}/backends)
target_compile_definitions(imgui PUBLIC IMGUI_IMPL_VULKAN_USE_VOLK)
target_link_libraries(imgui PUBLIC SDL3::SDL3-shared volk::volk_headers)

# valve sockets
set(BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(BUILD_TOOLS OFF CACHE BOOL "" FORCE)
add_subdirectory(ext/valvesockets EXCLUDE_FROM_ALL)

# box3d physics
add_subdirectory(ext/box3d EXCLUDE_FROM_ALL)

# entt
set(ENTT_BUILD_TESTING OFF CACHE BOOL "" FORCE)
add_subdirectory(ext/entt EXCLUDE_FROM_ALL)

# nanobind
add_subdirectory(ext/nanobind EXCLUDE_FROM_ALL)

# engine
add_subdirectory(xev)

# apps (enabled via -DMAKE_APP_<NAME>=ON)
option(MAKE_APP_DEMO "Build the demo app" OFF)
option(MAKE_APP_CHOO "Build the choo app" OFF)
option(MAKE_APP_DEMO_ANIM "Build the demo_anim app" ON)
option(MAKE_APP_EDITOR "Build the editor app" ON)

if(MAKE_APP_DEMO)
    add_subdirectory(app/demo)
endif()
if(MAKE_APP_CHOO)
    add_subdirectory(app/choo)
endif()
if(MAKE_APP_DEMO_ANIM)
    add_subdirectory(app/demo_anim)
endif()
if(MAKE_APP_EDITOR)
    add_subdirectory(app/editor)
endif()

# tools (enabled via -DMAKE_TOOL_<NAME>=ON)
option(MAKE_TOOL_PAXER "Build the PaXer tool" OFF)
option(MAKE_TOOL_BINDER "Build the Binder tool" OFF)

if (MAKE_TOOL_PAXER)
  add_subdirectory(tool/paxer)
endif()
if (MAKE_TOOL_BINDER)
  add_subdirectory(tool/binder)
endif()

# testing
enable_testing()
add_subdirectory(tests)

cmake_minimum_required(VERSION 3.22)
project(editor)

# Main Executable
file(GLOB_RECURSE SOURCE_FILES CONFIGURE_DEPENDS src/*.cpp)

add_executable(editor ${SOURCE_FILES})
target_include_directories(editor PRIVATE inc)
target_link_libraries(editor PRIVATE xev_core)
xev_add_app(editor)

cmake_minimum_required(VERSION 3.22)
project(binder)

# Main Executable
file(GLOB SOURCE_FILES src/*.cpp)

add_executable(binder ${SOURCE_FILES})
target_include_directories(binder PRIVATE inc)
target_link_libraries(binder PRIVATE xev_core)
xev_add_tool(binder)

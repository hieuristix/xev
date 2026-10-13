cmake_minimum_required(VERSION 3.22)
project(buxer)

# Main Executable
file(GLOB SOURCE_FILES src/*.cpp)

add_executable(buxer ${SOURCE_FILES})
target_include_directories(buxer PRIVATE inc)
target_link_libraries(buxer PRIVATE xev_core)
xev_add_tool(buxer)

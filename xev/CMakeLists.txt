cmake_minimum_required(VERSION 3.22)

file(GLOB_RECURSE SOURCE_FILES src/*.cpp)

add_library(xev_core STATIC ${SOURCE_FILES})
target_include_directories(xev_core
  PUBLIC inc ../ext/tinygltf ../ext/json/include ../ext/zpp_bits
  PRIVATE priv
)
target_link_libraries(xev_core PUBLIC imgui
  SDL3::SDL3-shared
  spdlog::spdlog
  volk::volk
  glm::glm
  VulkanMemoryAllocator
  GameNetworkingSockets::static
  box3d::box3d
  EnTT::EnTT
)
target_compile_definitions(xev_core PUBLIC VK_NO_PROTOTYPES)
if(XEV_DEV)
  target_compile_definitions(xev_core PUBLIC XEV_DEV)
endif()



#include <SDL3/SDL_vulkan.h>
#include <xev/logger.h>
#include <xev/window.h>

namespace xev {

Window::Window(std::string name) {
  create_window(name, 800, 600);
}

Window::Window(std::string name, uint32_t width, uint32_t height) {
  create_window(name, width, height);
}

Window::~Window() {
  if (m_window) {
    SDL_DestroyWindow(m_window);
    XEV_DEBUG("Window destroyed.");
  }
}

void Window::create_window(std::string name, uint32_t width, uint32_t height) {
  m_width = width;
  m_height = height;
  if (!SDL_WasInit(SDL_INIT_VIDEO)) {
    SDL_Init(SDL_INIT_VIDEO);
  }
#ifdef __APPLE__
  if (!SDL_Vulkan_GetVkGetInstanceProcAddr() &&
      !SDL_Vulkan_LoadLibrary(nullptr)) {
    SDL_Vulkan_LoadLibrary("/usr/local/lib/libvulkan.dylib");
  }
#endif
  m_window = SDL_CreateWindow(name.c_str(), width, height, SDL_WINDOW_VULKAN);
  XEV_ASSERT(m_window != nullptr, "SDL_CreateWindow failed: {}",
             SDL_GetError());
  XEV_DEBUG("Window '{}' created ({}x{}).", name, width, height);
}

}  // namespace xev

#pragma once
#include <cstdint>

#include <xev/volk.h>

struct SDL_Window;

namespace xev {

struct Device;
struct TaskGraph;

struct Imgui {
  Imgui(const Device& device,
        SDL_Window* window,
        uint32_t numFrameInFlight,
        VkFormat colorFormat = VK_FORMAT_R8G8B8A8_UNORM);
  ~Imgui();

  Imgui(const Imgui&) = delete;
  Imgui& operator=(const Imgui&) = delete;

  void new_frame() const;
  void draw(TaskGraph& tGraph, uint32_t colorImageId) const;
};

}  // namespace xev

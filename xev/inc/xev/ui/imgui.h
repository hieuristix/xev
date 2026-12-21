#pragma once
#include <cstdint>

#include <xev/volk.h>

struct SDL_Window;

namespace xev {

struct Device;
struct Engine;
struct TaskGraph;

struct Imgui {
  Imgui(const Imgui&) = delete;
  Imgui& operator=(const Imgui&) = delete;

  void new_frame() const;
  void draw(TaskGraph& tGraph, uint32_t colorImageId) const;

 private:
  friend struct Engine;
  Imgui(const Device& device,
        SDL_Window* window,
        uint32_t numFramesInFlight,
        VkFormat colorFormat = VK_FORMAT_R8G8B8A8_UNORM);
  ~Imgui();
};

}  // namespace xev

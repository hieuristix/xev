#pragma once
#include <cstdint>
#include <functional>

#include <xev/volk.h>

struct SDL_Window;
union SDL_Event;

namespace xev {

struct Device;
struct Engine;
struct TaskGraph;

struct Imgui {
  Imgui(const Imgui&) = delete;
  Imgui& operator=(const Imgui&) = delete;

  bool process_event(const SDL_Event& event) const;
  void draw(TaskGraph& tGraph,
            uint32_t colorImageId,
            const std::function<void()>& build) const;

 private:
  friend struct Engine;
  Imgui(const Device& device,
        SDL_Window* window,
        uint32_t numFramesInFlight,
        VkFormat colorFormat = VK_FORMAT_R8G8B8A8_UNORM);
  ~Imgui();
};

}  // namespace xev

#pragma once
#include <xev/volk.h>
#include <xev/resource/image.h>
#include <vector>

namespace xev {

struct Device;

struct Swapchain {
  Swapchain(const Device& device);
  ~Swapchain();

  Swapchain(const Swapchain&) = delete;
  Swapchain& operator=(const Swapchain&) = delete;
  Swapchain(Swapchain&&) = default;
  Swapchain& operator=(Swapchain&&) = delete;

  uint32_t width{0};
  uint32_t height{0};
  bool m_is_swapchain_dirty{false};

  Image& acquire_image(VkSemaphore swapchain_sem);
  void present();
  void reinit_swapchain();

  VkSemaphore get_render_sem() const { return m_render_sems[m_acquired_idx]; }
  VkSwapchainKHR get_swapchain() const { return m_swapchain; }

 private:
  const Device& m_device;
  VkSwapchainKHR m_swapchain{VK_NULL_HANDLE};
  VkSurfaceFormatKHR m_ideal_format{
      .format = VK_FORMAT_B8G8R8A8_UNORM,
      .colorSpace = VK_COLOR_SPACE_SRGB_NONLINEAR_KHR,
  };
  VkSurfaceFormatKHR m_surface_format{};

  uint32_t m_acquired_idx{0};
  std::vector<Image> m_images;
  std::vector<VkSemaphore> m_render_sems;

  void init_swapchain();
  void create_images();
  void destroy_images();
};

}  // namespace xev

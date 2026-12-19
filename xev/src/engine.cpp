#include <SDL3/SDL.h>
#include <filesystem>

#include <xev/private/device.h>

#include <xev/common.h>
#include <xev/engine.h>
#include <xev/filesystem/arxiv.h>
#include <xev/filesystem/fs.h>
#include <xev/filesystem/loose.h>
#include <xev/frame_context.h>
#include <xev/global_descriptor_set.h>
#include <xev/logger.h>
#include <xev/pipeline_manager.h>
#include <xev/resource_manager.h>
#include <xev/swapchain.h>

namespace xev {

Engine::Engine() {
  m_device = std::make_unique<Device>();
  resourceManager = std::make_unique<ResourceManager>(*m_device);
  hotExec = std::make_unique<HotExec>(*m_device);
}

Engine::Engine(SDL_Window* window) {
  m_device = std::make_unique<Device>(window);

  fileSys = std::make_unique<FileSystem>();
  fileSys->init_thread_pool();

  const char* base = SDL_GetBasePath();
  std::filesystem::path basePath = base ? std::filesystem::path(base) / ".."
                                        : std::filesystem::current_path();

  std::filesystem::path arxPath = basePath / "f0.arx";
  if (std::filesystem::exists(arxPath)) {
    XEV_WARN("[PipelineManager] Found shader archive: {}. Mounting...",
             arxPath.generic_string());
    fileSys->mount(ArxivMount{arxPath});
  } else {
    XEV_WARN(
        "[PipelineManager] '{}' not found. Falling back to loose 'shaders/' "
        "folder.",
        arxPath.generic_string());
    fileSys->mount(LooseMount{basePath / "shaders"});
  }

  swapchain = std::make_unique<Swapchain>(*m_device);
  resourceManager = std::make_unique<ResourceManager>(*m_device);
  hotExec = std::make_unique<HotExec>(*m_device);
  globalDescriptorSet = std::make_unique<GlobalDescriptorSet>(*m_device);
  pipelineManager = std::make_unique<PipelineManager>(
      *m_device, globalDescriptorSet->get_layout(), *fileSys);
  frameContext = std::make_unique<FrameContext>(
      *m_device, *resourceManager, swapchain->width, swapchain->height);
}

void Engine::wait_idle() const {
  if (m_device && m_device->device != VK_NULL_HANDLE) {
    vkDeviceWaitIdle(m_device->device);
  }
}

void Engine::submit_and_show(VkCommandBuffer cmd, const Image& image) {
  const auto& frame = frameContext->get_current_frame();

  const Image& swapchain_img = swapchain->acquire_image(frame.present_sem);

  vkResetFences(m_device->device, 1, &frame.render_fence);

  if (image.image != VK_NULL_HANDLE) {
    const_cast<Image&>(swapchain_img)
        .update_layout(cmd, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    const_cast<Image&>(swapchain_img).blit_from(cmd, image, VK_FILTER_LINEAR);
  }

  const_cast<Image&>(swapchain_img)
      .update_layout(cmd, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR);

  VkResult res_ = vkEndCommandBuffer(cmd);
  XEV_ASSERT_VK(res_, "Failed to end command buffer");

  VkSemaphoreSubmitInfo wait_info = {
      .sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO,
      .semaphore = frame.present_sem,
      .value = 1,
      .stageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT_KHR,
  };
  VkSemaphoreSubmitInfo signal_info = {
      .sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO,
      .semaphore = frame.render_sem,
      .value = 1,
      .stageMask = VK_PIPELINE_STAGE_2_ALL_GRAPHICS_BIT,
  };
  VkCommandBufferSubmitInfo cmd_info = {
      .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO,
      .commandBuffer = cmd,
  };
  VkSubmitInfo2 submit_info = {
      .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO_2,
      .waitSemaphoreInfoCount = 1,
      .pWaitSemaphoreInfos = &wait_info,
      .commandBufferInfoCount = 1,
      .pCommandBufferInfos = &cmd_info,
      .signalSemaphoreInfoCount = 1,
      .pSignalSemaphoreInfos = &signal_info,
  };

  res_ = vkQueueSubmit2(m_device->graphics_queue, 1, &submit_info,
                        frame.render_fence);
  XEV_ASSERT_VK(res_, "Failed to submit queue");

  swapchain->present(frame.render_sem);

  frameContext->release_frame();
}

Engine::~Engine() {
  wait_idle();
  while (!m_extensions.empty()) {
    m_extensions.pop_back();
  }
}
Engine::Engine(Engine&&) = default;
Engine& Engine::operator=(Engine&&) = default;

}  // namespace xev

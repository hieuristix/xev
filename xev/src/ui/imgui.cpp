#include <SDL3/SDL.h>
#include <imgui.h>
#include <imgui_impl_sdl3.h>
#include <imgui_impl_vulkan.h>

#include <xev/private/device.h>
#include <xev/task_graph/task_graph.h>
#include <xev/ui/imgui.h>

namespace xev {

Imgui::Imgui(const Device& device,
             SDL_Window* window,
             uint32_t numFramesInFlight,
             VkFormat colorFormat) {
  ::ImGui::CreateContext();
  ::ImGui::StyleColorsDark();

  ImGui_ImplSDL3_InitForVulkan(window);

  ImGui_ImplVulkan_InitInfo initInfo = {
      .ApiVersion = VK_API_VERSION_1_3,
      .Instance = device.instance,
      .PhysicalDevice = device.physical_device,
      .Device = device.device,
      .QueueFamily = device.queue_family.graphics.value().idx,
      .Queue = device.graphics_queue,
      .DescriptorPoolSize = 16,
      .MinImageCount = numFramesInFlight,
      .ImageCount = numFramesInFlight,
      .PipelineInfoMain =
          {
              .MSAASamples = VK_SAMPLE_COUNT_1_BIT,
              .PipelineRenderingCreateInfo =
                  {
                      .sType =
                          VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO_KHR,
                      .colorAttachmentCount = 1,
                      .pColorAttachmentFormats = &colorFormat,
                  },
          },
      .UseDynamicRendering = true,
  };

  ImGui_ImplVulkan_Init(&initInfo);
}

Imgui::~Imgui() {
  ImGui_ImplVulkan_Shutdown();
  ImGui_ImplSDL3_Shutdown();
  ::ImGui::DestroyContext();
}

bool Imgui::process_event(const SDL_Event& event) const {
  return ImGui_ImplSDL3_ProcessEvent(&event);
}

void Imgui::draw(TaskGraph& tGraph,
                 uint32_t colorImageId,
                 const std::function<void()>& build) const {
  ImGui_ImplVulkan_NewFrame();
  ImGui_ImplSDL3_NewFrame();
  ::ImGui::NewFrame();

  build();
  ::ImGui::Render();
  tGraph.track_task(
      {}, {{colorImageId, TaskResourceFlag::WRITE_COLOR_ATTACHMENT}},
      [](VkCommandBuffer cmdbuf) {
        ImGui_ImplVulkan_RenderDrawData(::ImGui::GetDrawData(), cmdbuf);
      });
}

}  // namespace xev

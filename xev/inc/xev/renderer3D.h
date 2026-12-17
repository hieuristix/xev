#pragma once
#include <span>

#include <xev/frame_context.h>
#include <xev/pipeline/mesh.h>
#include <xev/pipeline/skinning.h>
#include <xev/resource/buffer_array.h>
#include <xev/volk.h>

namespace xev {

struct Scene;
struct Camera;
struct PipelineManager;
struct GlobalDescriptorSet;
struct TaskGraph;

struct Renderer3D {
  Renderer3D(PipelineManager& pipelineManager,
             ResourceManager& resourceManager,
             uint32_t numFrameInFlight);
  ~Renderer3D();

  void draw(TaskGraph& tGraph,
            uint32_t colorImageId,
            uint32_t depthImageId,
            const GlobalDescriptorSet& desc_set,
            const Scene& scene,
            const Camera& camera,
            uint32_t width,
            uint32_t height,
            const uint32_t currFrameIdx = 0);

  void upload_skinning(uint32_t currFrameIdx, std::span<const glm::mat4> data);

  static constexpr uint32_t MAX_LIGHTS = 1000;
  static constexpr uint32_t MAX_SHADOW_LIGHTS = 3;
  static constexpr uint32_t MAX_BONES = 256;
  static constexpr uint32_t MAX_ANIMATION_INSTANCE = 16;

 private:
  void dispatch_skinning(VkCommandBuffer cmdbuf);
  void wait_skinning(VkCommandBuffer cmdbuf);

  PipelineManager& m_pipelineManager;
  ResourceManager& m_resourceManager;

  pipe::Mesh m_pipeMesh;
  std::vector<pipe::Mesh::DrawInfo> m_meshInfos;

  pipe::Skinning m_pipeSkinning;
  std::vector<pipe::Skinning::DispatchInfo> m_skinningInfos;
  BufferArray m_bufArrBoneTransforms{
      FrameContext::MAX_IN_FLIGHT, MAX_BONES * sizeof(glm::mat4),
      VK_BUFFER_USAGE_STORAGE_BUFFER_BIT |
          VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT,
      VMA_MEMORY_USAGE_AUTO};
  std::array<uint32_t, FrameContext::MAX_IN_FLIGHT> m_numBones{};
};

}  // namespace xev

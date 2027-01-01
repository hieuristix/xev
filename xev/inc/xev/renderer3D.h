#pragma once
#include <array>
#include <cstdint>
#include <utility>
#include <vector>

#include <entt/entt.hpp>

#include <xev/frame_context.h>
#include <xev/pipeline/mesh.h>
#include <xev/pipeline/skinning.h>
#include <xev/resource/arena.h>
#include <xev/resource/buffer_array.h>
#include <xev/resource/material.h>
#include <xev/volk.h>

namespace xev {

struct Scene;
struct Camera;
struct PipelineManager;
struct ResourceManager;
struct GlobalDescriptorSet;
struct TaskGraph;

// renderer3d buffer capacity limits (per frame-in-flight slot)
constexpr uint64_t FRAME_ARENA_SIZE   = 1ull << 20;  // 1 mb per frame
constexpr uint64_t SKINNED_ARENA_SIZE = 8ull << 20;  // 8 mb per frame
constexpr uint32_t MAX_MATERIALS      = 1024;

// caller-owned gpu submission arenas, material buffer, and draw lists
struct RenderBuffers {
  // scratch per-entity entry sorted and collapsed into meshInfos
  struct DrawItem {
    VkDeviceAddress vertAddr = 0;
#ifdef XEV_DEV
    VkDeviceAddress faceAddr = 0;
#else
    VkBuffer faceBuffer = VK_NULL_HANDLE;
#endif
    uint32_t faceCount = 0;
    pipe::Mesh::InstanceData instance;

    bool same_mesh(const DrawItem& other) const;
    bool operator<(const DrawItem& other) const;
  };

  std::vector<DrawItem> drawItems;
  std::vector<pipe::Mesh::DrawInfo> meshInfos;
  std::vector<pipe::Skinning::DispatchInfo> skinningInfos;
  std::vector<std::pair<entt::entity, VkDeviceAddress>> animBoneAddrs;
  std::array<uint64_t, FrameContext::MAX_IN_FLIGHT> syncedMatVersion{};

  // single buffer partitioned across MAX_IN_FLIGHT frame slots via reset_range
  Arena frameArena{FrameContext::MAX_IN_FLIGHT * FRAME_ARENA_SIZE,
                   VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT |
                       VK_BUFFER_USAGE_STORAGE_BUFFER_BIT |
                       VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT,
                   VMA_MEMORY_USAGE_AUTO};
  Arena skinnedArena{FrameContext::MAX_IN_FLIGHT * SKINNED_ARENA_SIZE,
                     VK_BUFFER_USAGE_STORAGE_BUFFER_BIT |
                         VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT,
                     VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE};

  // persistent across frames so unchanged materials upload 0 bytes/frame
  BufferArray materials{FrameContext::MAX_IN_FLIGHT,
                        MAX_MATERIALS * sizeof(MaterialGPU),
                        VK_BUFFER_USAGE_STORAGE_BUFFER_BIT |
                            VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT,
                        VMA_MEMORY_USAGE_AUTO};

  void alloc(const ResourceManager& manager);
  void free(const ResourceManager& manager);
  void begin_frame(uint32_t frameIdx);
};

// stateless 3d render system: owns only pipelines, writes into caller's buffers
struct Renderer3D {
  explicit Renderer3D(PipelineManager& pipelineManager);
  ~Renderer3D();

  void draw(TaskGraph& tGraph,
            uint32_t colorImageId,
            uint32_t depthImageId,
            const GlobalDescriptorSet& desc_set,
            RenderBuffers& bufs,
            const Scene& scene,
            const Camera& camera,
            uint32_t width,
            uint32_t height,
            const uint32_t currFrameIdx = 0);

 private:
  void wait_skinning(VkCommandBuffer cmdbuf);

  PipelineManager& m_pipelineManager;
  pipe::Mesh m_pipeMesh;
  pipe::Skinning m_pipeSkinning;
};

}  // namespace xev

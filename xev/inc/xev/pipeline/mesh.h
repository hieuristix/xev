#pragma once
#include <cstdint>
#include <span>

#include <glm/glm.hpp>

#include <xev/pipeline/pipeline.h>

namespace xev {
struct Camera;
}  // namespace xev

namespace xev::pipe {

struct Mesh : public RenderPipeline {
  // in-sync with shaders/mesh.slang
  struct PushConst {
    glm::mat4 viewProj;
    glm::vec3 camXYZ;
    uint32_t padding;
    VkDeviceAddress sceneBuffer;
    VkDeviceAddress vertexBuffer;
    VkDeviceAddress instanceBuffer;
#ifdef XEV_DEV
    VkDeviceAddress indexBuffer;
#endif
  };

  // in-sync with shaders/mesh.slang (80 bytes, matches spir-v 16-byte stride)
  struct InstanceData {
    glm::mat4 modelMat{1.0f};
    uint32_t matId = 0;
#ifdef XEV_DEV
    uint32_t wireframeMode = 0;
    uint32_t pad0          = 0;
    uint32_t pad1          = 0;
#else
    uint32_t pad0 = 0;
    uint32_t pad1 = 0;
    uint32_t pad2 = 0;
#endif
  };

  static_assert(sizeof(PushConst) <= 128);
  static_assert(sizeof(InstanceData) == 80);

  struct DrawInfo {
    VkDeviceAddress vertAddr = 0;
#ifdef XEV_DEV
    VkDeviceAddress faceAddr = 0;
#else
    VkBuffer faceBuffer = VK_NULL_HANDLE;
#endif
    VkDeviceAddress instanceAddr = 0;
    uint32_t faceCount           = 0;
    uint32_t instanceCount       = 0;
  };

  Mesh() {
    info.shaderVertSrc    = "mesh.spv";
    info.shaderFragSrc    = "mesh.spv";
    info.pushConstSize    = sizeof(Mesh::PushConst);
    info.enableBlending   = false;
    info.topology         = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    info.polygonMode      = VK_POLYGON_MODE_FILL;
    info.cullMode         = VK_CULL_MODE_BACK_BIT;
    info.frontFace        = VK_FRONT_FACE_CLOCKWISE;
    info.multisampleCount = VK_SAMPLE_COUNT_1_BIT;
    info.enableDepth      = true;
  }

  void draw(VkCommandBuffer cmdbuf,
            VkDeviceAddress sceneBufAddr,
            const Camera& camera,
            std::span<const DrawInfo> drawInfos,
            uint32_t width,
            uint32_t height);
};

}  // namespace xev::pipe

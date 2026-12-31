#pragma once
#include <xev/pipeline/pipeline.h>
#include <cstdint>
#include <glm/glm.hpp>
#include <span>

namespace xev {
struct Camera;
}  // namespace xev

namespace xev::pipe {

struct Mesh : public RenderPipeline {
  // this is in-sync with shaders/mesh.slang
  struct PushConst {
    glm::mat4 viewProj;
    glm::mat4 modelMat;
    glm::vec3 camXYZ;
#ifdef XEV_DEV
    uint32_t wireframeMode;
#endif
    VkDeviceAddress sceneBuffer;
    VkDeviceAddress vertexBuffer;
#ifdef XEV_DEV
    VkDeviceAddress indexBuffer;
#endif
    uint32_t matID;
    uint32_t padding;
  };

  struct DrawInfo {
    VkDeviceAddress vertAddr = 0;
#ifdef XEV_DEV
    VkDeviceAddress faceAddr = 0;
    uint32_t wireframeMode   = 0;
#else
    VkBuffer faceBuffer = VK_NULL_HANDLE;
#endif
    uint32_t faceCount = 0;
    uint32_t matId     = 0;
    glm::mat4 modelMat{1.0f};

    bool operator<(const DrawInfo& other) const {
#ifndef XEV_DEV
      if (faceBuffer != other.faceBuffer) return faceBuffer < other.faceBuffer;
#endif
      if (matId != other.matId) return matId < other.matId;
      return vertAddr < other.vertAddr;
    }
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

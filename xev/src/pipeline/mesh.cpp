#include <xev/camera.h>
#include <xev/logger.h>
#include <xev/pipeline/mesh.h>

namespace xev::pipe {

void Mesh::draw(VkCommandBuffer cmdbuf,
                VkDeviceAddress sceneBufAddr,
                const Camera& camera,
                std::span<const Mesh::DrawInfo> drawInfos,
                uint32_t width,
                uint32_t height) {
  vkCmdBindPipeline(cmdbuf, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);

  VkViewport viewport = {
      .x        = 0,
      .y        = 0,
      .width    = static_cast<float>(width),
      .height   = static_cast<float>(height),
      .minDepth = 0.f,
      .maxDepth = 1.f,
  };
  vkCmdSetViewport(cmdbuf, 0, 1, &viewport);

  VkRect2D scissor = {
      .offset = {},
      .extent = {width, height},
  };
  vkCmdSetScissor(cmdbuf, 0, 1, &scissor);

  glm::mat4 view_proj = camera.create_vp_mat();

#ifndef XEV_DEV
  VkBuffer prevFaceBuf = VK_NULL_HANDLE;
#endif

  for (const auto& info : drawInfos) {
#ifndef XEV_DEV
    if (info.faceBuffer != prevFaceBuf) {
      vkCmdBindIndexBuffer(cmdbuf, info.faceBuffer, 0, VK_INDEX_TYPE_UINT32);
      prevFaceBuf = info.faceBuffer;
    }
#endif

    PushConst push_const = {
        .viewProj = view_proj,
        .modelMat = info.modelMat,
        .camXYZ   = camera.pos,
#ifdef XEV_DEV
        .wireframeMode = info.wireframeMode,
#endif
        .sceneBuffer  = sceneBufAddr,
        .vertexBuffer = info.vertAddr,
#ifdef XEV_DEV
        .indexBuffer = info.faceAddr,
#endif
        .matID = info.matId,
    };

    vkCmdPushConstants(
        cmdbuf, layout,
        VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0,
        sizeof(PushConst), &push_const);
#ifdef XEV_DEV
    vkCmdDraw(cmdbuf, info.faceCount * 3, 1, 0, 0);
#else
    vkCmdDrawIndexed(cmdbuf, info.faceCount * 3, 1, 0, 0, 0);
#endif
  }
}

}  // namespace xev::pipe

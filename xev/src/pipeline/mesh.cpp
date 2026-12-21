#include <xev/camera.h>
#include <xev/logger.h>
#include <xev/pipeline/mesh.h>
#include <xev/resource/scene.h>

namespace xev::pipe {

void Mesh::draw(VkCommandBuffer cmdbuf,
                const Scene& scene,
                const Camera& camera,
                const std::vector<Mesh::DrawInfo>& drawInfos,
                uint32_t width,
                uint32_t height,
                uint32_t currFrameIdx,
                bool useSkinned) {
  vkCmdBindPipeline(cmdbuf, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);

  VkViewport viewport = {
      .x = 0,
      .y = 0,
      .width = static_cast<float>(width),
      .height = static_cast<float>(height),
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
  uint32_t prev_mesh_id = static_cast<uint32_t>(-1);
  VkDeviceAddress vert_addr{0};
#endif
  for (const auto& info : drawInfos) {
    const xev::Mesh& mesh = scene.meshes[info.meshId];
#ifndef XEV_DEV
    if (info.meshId != prev_mesh_id) {
      mesh.bind(cmdbuf, vert_addr);
      prev_mesh_id = info.meshId;
    }
#endif

    PushConst push_const = {
        .viewProj = view_proj,
        .modelMat = mesh.get_model_mat(),
        .camXYZ = camera.pos,
#ifdef XEV_DEV
        .wireframeMode = static_cast<uint32_t>(mesh.wireframeMode),
#endif
        .sceneBuffer = scene.bufScene.addr,
        .vertexBuffer = (useSkinned && mesh.is_skinned())
                            ? mesh.get_skinned_vert_addr(currFrameIdx)
                            : mesh.get_vert_addr(),
#ifdef XEV_DEV
        .indexBuffer = mesh.get_face_addr(),
#endif
        .matID = mesh.get_material_id(),
    };

    vkCmdPushConstants(
        cmdbuf, layout,
        VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0,
        sizeof(PushConst), &push_const);
#ifdef XEV_DEV
    vkCmdDraw(cmdbuf, mesh.get_face_count() * 3, 1, 0, 0);
#else
    vkCmdDrawIndexed(cmdbuf, mesh.get_face_count() * 3, 1, 0, 0, 0);
#endif
  }
}

}  // namespace xev::pipe

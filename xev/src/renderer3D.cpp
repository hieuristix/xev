#include <xev/camera.h>
#include <xev/global_descriptor_set.h>
#include <xev/logger.h>
#include <xev/pipeline/mesh.h>
#include <xev/pipeline_manager.h>
#include <xev/renderer3D.h>
#include <xev/resource/scene.h>
#include <xev/task_graph/task_graph.h>

namespace xev {

Renderer3D::Renderer3D(PipelineManager& pipelineManager,
                       ResourceManager& resourceManager,
                       uint32_t numFrameInFlight)
    : m_pipelineManager(pipelineManager), m_resourceManager(resourceManager) {
  m_pipeMesh.info.colorFormat = VK_FORMAT_R8G8B8A8_UNORM;
  m_pipeMesh.info.depthFormat = VK_FORMAT_D32_SFLOAT;
  m_pipeMesh.info.multisampleCount = VK_SAMPLE_COUNT_1_BIT;
  m_pipelineManager.create(m_pipeMesh);
  m_pipelineManager.create(m_pipeSkinning);
  m_resourceManager.alloc(m_bufArrBoneTransforms);
}

Renderer3D::~Renderer3D() {
  m_pipelineManager.destroy(m_pipeMesh);
  m_pipelineManager.destroy(m_pipeSkinning);
  m_resourceManager.free(m_bufArrBoneTransforms);
}

void Renderer3D::wait_skinning(VkCommandBuffer cmdbuf) {
  // need vertex data available before skinning
  const VkMemoryBarrier2 barrier = {
      .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2,
      .srcStageMask = VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
      .srcAccessMask = VK_ACCESS_2_SHADER_WRITE_BIT,
      .dstStageMask = VK_PIPELINE_STAGE_2_VERTEX_SHADER_BIT,
      .dstAccessMask = VK_ACCESS_2_SHADER_READ_BIT,
  };
  const VkDependencyInfo info = {
      .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
      .memoryBarrierCount = 1,
      .pMemoryBarriers = &barrier,
  };
  vkCmdPipelineBarrier2(cmdbuf, &info);
}

void Renderer3D::draw(TaskGraph& tGraph,
                      uint32_t colorImageId,
                      uint32_t depthImageId,
                      const GlobalDescriptorSet& desc_set,
                      const Scene& scene,
                      const Camera& camera,
                      uint32_t width,
                      uint32_t height,
                      const uint32_t currFrameIdx) {
  XEV_ASSERT(scene.on_device());

  m_meshInfos.clear();
  m_skinningInfos.clear();

  bool hasBones = m_numBones[currFrameIdx] > 0;

  for (uint32_t i = 0; i < scene.meshes.size(); ++i) {
    const auto& mesh = scene.meshes[i];
    if (!mesh.isVisible) continue;
    if (!camera.can_see(mesh)) continue;

    m_meshInfos.push_back({
        .meshId = static_cast<uint32_t>(i),
        .materialId = mesh.get_material_id(),
    });

    if (!hasBones || !mesh.is_skinned()) continue;

    m_skinningInfos.push_back({
        .boneTransforms = m_bufArrBoneTransforms.get_addr(currFrameIdx),
        .boneIndices = mesh.get_bone_indices_addr(),
        .boneWeights = mesh.get_bone_weights_addr(),
        .iVertBuf = mesh.get_vert_addr(),
        .oVertBuf = mesh.get_skinned_vert_addr(currFrameIdx),
        .offset = 0,
        .count = mesh.get_vertex_count(),
    });
  }

  if (!m_skinningInfos.empty()) {
    tGraph.track_task(
        {}, {},
        [this](VkCommandBuffer cmdbuf) {
          dispatch_skinning(cmdbuf);
          wait_skinning(cmdbuf);
        },
        true);
  }

  tGraph.track_task(
      {},
      {
          {colorImageId, TaskResourceFlag::WRITE_COLOR_ATTACHMENT},
          {depthImageId, TaskResourceFlag::WRITE_DEPTH_ATTACHMENT},
      },
      [this, &desc_set, &scene, &camera, width, height, currFrameIdx,
       hasBones](VkCommandBuffer cmdbuf) {
        desc_set.bind(cmdbuf, m_pipeMesh.layout);
        m_pipeMesh.draw(cmdbuf, scene, camera, m_meshInfos, width, height,
                        currFrameIdx, hasBones);
      });
}

void Renderer3D::upload_skinning(uint32_t currFrameIdx,
                                 std::span<const glm::mat4> transforms) {
  // URGENT TODO This function is incomplete without proper syncing
  // this it update regularly, direct upload can cause performance issue
  XEV_ASSERT(currFrameIdx < m_bufArrBoneTransforms.numBuffer);
  XEV_ASSERT(transforms.size() <= MAX_BONES);
  m_bufArrBoneTransforms.write(currFrameIdx, transforms.data(),
                               transforms.size_bytes(), 0);
  m_numBones[currFrameIdx] = static_cast<uint32_t>(transforms.size());
}

void Renderer3D::dispatch_skinning(VkCommandBuffer cmdbuf) {
  m_pipeSkinning.dispatch(cmdbuf, m_skinningInfos);
}

}  // namespace xev

#include <algorithm>
#include <span>
#include <utility>

#include <xev/camera.h>
#include <xev/global_descriptor_set.h>
#include <xev/logger.h>
#include <xev/pipeline/mesh.h>
#include <xev/pipeline_manager.h>
#include <xev/renderer3D.h>
#include <xev/resource_manager.h>
#include <xev/scene/scene.h>
#include <xev/scene_buffer.h>
#include <xev/task_graph/task_graph.h>

namespace xev {
namespace {

// lazily sync an animator's bone palette once per draw call
VkDeviceAddress sync_bones(RenderBuffers& bufs,
                           const Scene& scene,
                           entt::entity animator) {
  for (const auto& [animEnt, addr] : bufs.animBoneAddrs) {
    if (animEnt == animator) return addr;
  }

  const auto* anim = scene.registry.try_get<Animator>(animator);
  if (!anim || anim->skinningMats.empty()) return 0;

  bufs.frameArena.align(16);
  const VkDeviceAddress addr = bufs.frameArena.curr_addr();
  bufs.frameArena.write(anim->skinningMats.data(),
                        anim->skinningMats.size() * sizeof(glm::mat4));
  bufs.animBoneAddrs.emplace_back(animator, addr);
  return addr;
}

// reserve deformed vertex storage and queue a skinning compute dispatch
VkDeviceAddress queue_skinning(RenderBuffers& bufs,
                               const Mesh& mesh,
                               VkDeviceAddress boneAddr) {
  const uint32_t vCount = mesh.get_vertex_count();
  const VkDeviceAddress outAddr =
      bufs.skinnedArena.reserve(vCount * sizeof(Mesh::Vertex));

  bufs.skinningInfos.push_back({
      .boneTransforms = boneAddr,
      .boneIndices    = mesh.get_bone_indices_addr(),
      .boneWeights    = mesh.get_bone_weights_addr(),
      .iVertBuf       = mesh.get_vert_addr(),
      .oVertBuf       = outAddr,
      .offset         = 0,
      .count          = vCount,
  });
  return outAddr;
}

// queue visible drawables, queue skinning, and sort to group matching meshes
void queue_draws(RenderBuffers& bufs,
                 const Scene& scene,
                 const Camera& camera) {
  bufs.drawItems.clear();
  bufs.animBoneAddrs.clear();

  for (auto [e, tf, mr] : scene.view<Transform, MeshRef>().each()) {
    if (!mr.visible || mr.meshId >= scene.meshes.size()) continue;
    const Mesh& mesh = scene.meshes[mr.meshId];
    if (!mesh.on_device() || !camera.can_see(mesh)) continue;

    VkDeviceAddress vertAddr = mesh.get_vert_addr();
    if (mesh.is_skinned() && mr.animator != entt::null) {
      if (const VkDeviceAddress boneAddr =
              sync_bones(bufs, scene, mr.animator)) {
        vertAddr = queue_skinning(bufs, mesh, boneAddr);
      }
    }

    bufs.drawItems.push_back({
        .vertAddr = vertAddr,
#ifdef XEV_DEV
        .faceAddr = mesh.get_face_addr(),
#else
        .faceBuffer = mesh.get_face_buffer(),
#endif
        .faceCount = mesh.get_face_count(),
        .instance =
            {
                .modelMat = tf.world,
                .matId    = (mr.matId < scene.materials.size()) ? mr.matId : 0u,
#ifdef XEV_DEV
                .wireframeMode = static_cast<uint32_t>(mr.wireframe),
#endif
            },
    });
  }

  std::sort(bufs.drawItems.begin(), bufs.drawItems.end());
}

// stream sorted instances into frameArena and emit instanced meshInfos
void upload_instances(RenderBuffers& bufs) {
  if (bufs.drawItems.empty()) return;

  bufs.frameArena.align(16);
  const size_t n = bufs.drawItems.size();

  for (size_t i = 0; i < n;) {
    const VkDeviceAddress batchAddr = bufs.frameArena.curr_addr();

    const auto& first = bufs.drawItems[i];
    uint32_t count    = 0;
    while (i < n && first.same_mesh(bufs.drawItems[i])) {
      bufs.frameArena.write(&bufs.drawItems[i].instance,
                            sizeof(pipe::Mesh::InstanceData));
      ++i;
      ++count;
    }

    bufs.meshInfos.push_back({
        .vertAddr = first.vertAddr,
#ifdef XEV_DEV
        .faceAddr = first.faceAddr,
#else
        .faceBuffer = first.faceBuffer,
#endif
        .instanceAddr  = batchAddr,
        .faceCount     = first.faceCount,
        .instanceCount = count,
    });
  }
}

// stream scene lights directly into frameArena without pre-counting
std::pair<VkDeviceAddress, uint32_t> upload_lights(Arena& frameArena,
                                                   const Scene& scene) {
  frameArena.align(16);
  const VkDeviceAddress addr = frameArena.curr_addr();

  uint32_t count = 0;

  for (auto [e, tf, li] : scene.view<Transform, Light>().each()) {
    glm::vec3 dir{0.0f, 0.0f, 1.0f};
    if (li.type != LightType::POINT) {
      glm::vec3 fwd(tf.world[2]);
      float len = glm::length(fwd);
      if (len > 1e-6f) dir = fwd / len;
    }

    LightGPU lg = {
        .type         = static_cast<uint32_t>(li.type),
        .position     = glm::vec3(tf.world[3]),
        .direction    = dir,
        .color        = li.color,
        .range        = li.range,
        .intensity    = li.intensity,
        .offset       = li.offset,
        .shadowmap_id = li.shadowmapId,
    };
    frameArena.write(&lg, sizeof(LightGPU));
    count++;
  }

  return {addr, count};
}

// update persistent materials buffer only when scene.materialsVersion changed
void sync_materials(RenderBuffers& bufs,
                    const Scene& scene,
                    uint32_t frameIdx) {
  if (bufs.syncedMatVersion[frameIdx] == scene.materialsVersion) return;

  auto* matsDst = bufs.materials.map<MaterialGPU>(frameIdx);
  const size_t numMats =
      std::min<size_t>(scene.materials.size(), MAX_MATERIALS);

  if (numMats == 0) {
    // fallback slot 0 when scene has no materials yet
    matsDst[0] = {
        .albedo     = {0, 0, 0, 0},
        .metal_coef = 0.0f,
        .rough_coef = 0.0f,
        .emiss_coef = 0.0f,

        .albedo_texid             = INVALID_INDEX,
        .metallic_roughness_texid = INVALID_INDEX,
    };
  } else {
    for (size_t i = 0; i < numMats; ++i) {
      const auto& m = scene.materials[i];
      matsDst[i]    = {
             .albedo     = m.albedo,
             .metal_coef = m.metal_coef,
             .rough_coef = m.rough_coef,
             .emiss_coef = m.emiss_coef,

             .albedo_texid             = scene.tex_id(m.albedo_texid),
             .metallic_roughness_texid = scene.tex_id(m.metallic_roughness_texid),
      };
    }
  }
  bufs.syncedMatVersion[frameIdx] = scene.materialsVersion;
}

// pack per-pass environment, exposure, and buffer addresses into frameArena
VkDeviceAddress upload_scene_buffer(Arena& frameArena,
                                    const Scene& scene,
                                    const Camera& camera,
                                    VkDeviceAddress lightsAddr,
                                    uint32_t numLights,
                                    VkDeviceAddress matsAddr) {
  SceneBuffer sb = {
      .ambient_color     = scene.env.ambientColor,
      .ambient_intensity = scene.env.ambientIntensity,
      .exposure          = camera.exposure(),

      .fog_color   = scene.env.fogColor,
      .fog_density = scene.env.fogDensity,

      .light_buffer_address    = lightsAddr,
      .num_lights              = numLights,
      .material_buffer_address = matsAddr,
  };

  frameArena.align(16);
  const VkDeviceAddress addr = frameArena.curr_addr();
  frameArena.write(&sb, sizeof(SceneBuffer));
  return addr;
}

}  // namespace

bool RenderBuffers::DrawItem::same_mesh(const DrawItem& other) const {
#ifdef XEV_DEV
  return faceAddr == other.faceAddr && vertAddr == other.vertAddr &&
         faceCount == other.faceCount;
#else
  return faceBuffer == other.faceBuffer && vertAddr == other.vertAddr &&
         faceCount == other.faceCount;
#endif
}

bool RenderBuffers::DrawItem::operator<(const DrawItem& other) const {
#ifdef XEV_DEV
  if (faceAddr != other.faceAddr) return faceAddr < other.faceAddr;
#else
  if (faceBuffer != other.faceBuffer) return faceBuffer < other.faceBuffer;
#endif
  if (vertAddr != other.vertAddr) return vertAddr < other.vertAddr;
  if (faceCount != other.faceCount) return faceCount < other.faceCount;
  return instance.matId < other.instance.matId;
}

void RenderBuffers::alloc(const ResourceManager& manager) {
  manager.alloc(frameArena);
  manager.alloc(skinnedArena);
  manager.alloc(materials);
  syncedMatVersion.fill(0);
}

void RenderBuffers::free(const ResourceManager& manager) {
  manager.free(frameArena);
  manager.free(skinnedArena);
  manager.free(materials);
  syncedMatVersion.fill(0);
}

void RenderBuffers::begin_frame(uint32_t frameIdx) {
  meshInfos.clear();
  skinningInfos.clear();
  frameArena.reset_range(frameIdx * FRAME_ARENA_SIZE, FRAME_ARENA_SIZE);
  skinnedArena.reset_range(frameIdx * SKINNED_ARENA_SIZE, SKINNED_ARENA_SIZE);
}

Renderer3D::Renderer3D(PipelineManager& pipelineManager)
    : m_pipelineManager(pipelineManager) {
  m_pipeMesh.info.colorFormat      = VK_FORMAT_R8G8B8A8_UNORM;
  m_pipeMesh.info.depthFormat      = VK_FORMAT_D32_SFLOAT;
  m_pipeMesh.info.multisampleCount = VK_SAMPLE_COUNT_1_BIT;

  m_pipelineManager.create(m_pipeMesh);
  m_pipelineManager.create(m_pipeSkinning);
}

Renderer3D::~Renderer3D() {
  m_pipelineManager.destroy(m_pipeMesh);
  m_pipelineManager.destroy(m_pipeSkinning);
}

void Renderer3D::wait_skinning(VkCommandBuffer cmdbuf) {
  // need vertex data available before skinning
  const VkMemoryBarrier2 barrier = {
      .sType         = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2,
      .srcStageMask  = VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
      .srcAccessMask = VK_ACCESS_2_SHADER_WRITE_BIT,
      .dstStageMask  = VK_PIPELINE_STAGE_2_VERTEX_SHADER_BIT,
      .dstAccessMask = VK_ACCESS_2_SHADER_READ_BIT,
  };
  const VkDependencyInfo info = {
      .sType              = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
      .memoryBarrierCount = 1,
      .pMemoryBarriers    = &barrier,
  };
  vkCmdPipelineBarrier2(cmdbuf, &info);
}

void Renderer3D::draw(TaskGraph& tGraph,
                      uint32_t colorImageId,
                      uint32_t depthImageId,
                      const GlobalDescriptorSet& desc_set,
                      RenderBuffers& bufs,
                      const Scene& scene,
                      const Camera& camera,
                      uint32_t width,
                      uint32_t height,
                      const uint32_t currFrameIdx) {
  const size_t meshOffset = bufs.meshInfos.size();
  const size_t skinOffset = bufs.skinningInfos.size();

  queue_draws(bufs, scene, camera);
  upload_instances(bufs);
  auto [lightsAddr, numLights] = upload_lights(bufs.frameArena, scene);
  sync_materials(bufs, scene, currFrameIdx);
  const VkDeviceAddress sceneBufAddr =
      upload_scene_buffer(bufs.frameArena, scene, camera, lightsAddr, numLights,
                          bufs.materials.get_addr(currFrameIdx));

  const size_t skinCount = bufs.skinningInfos.size() - skinOffset;
  const size_t meshCount = bufs.meshInfos.size() - meshOffset;

  if (skinCount > 0) {
    tGraph.track_task(
        {}, {},
        [this, &bufs, skinOffset, skinCount](VkCommandBuffer cmdbuf) {
          m_pipeSkinning.dispatch(
              cmdbuf,
              std::span(bufs.skinningInfos).subspan(skinOffset, skinCount));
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
      [this, &desc_set, &bufs, meshOffset, meshCount, sceneBufAddr,
       cam = camera, width, height](VkCommandBuffer cmdbuf) {
        desc_set.bind(cmdbuf, m_pipeMesh.layout);
        m_pipeMesh.draw(
            cmdbuf, sceneBufAddr, cam,
            std::span(bufs.meshInfos).subspan(meshOffset, meshCount), width,
            height);
      });
}

}  // namespace xev

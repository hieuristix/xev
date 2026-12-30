#pragma once
#include <cstdint>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include <entt/entt.hpp>

#include <xev/animation/action.h>
#include <xev/animation/skeleton.h>
#include <xev/camera.h>
#include <xev/resource/image.h>
#include <xev/resource/material.h>
#include <xev/resource/mesh.h>
#include <xev/scene/components.h>
#include <xev/scene/entity.h>

namespace xev {

struct ResourceManager;
struct HotExec;
struct GlobalDescriptorSet;

struct Scene {
  Scene()  = default;
  ~Scene() = default;

  entt::registry registry;
  Environment env;
  Camera active_cam;

  // level-scoped resource pools owned by the scene
  std::vector<Mesh> meshes;
  std::vector<Material> materials;
  std::vector<Image> images;
  std::vector<uint32_t> imageTexIds;
  std::vector<Skeleton> skeletons;
  std::vector<Action> actions;
  uint64_t materialsVersion = 1;

  // entity api
  Entity create(std::string_view name = "Entity", uint64_t uuid = 0);
  Entity duplicate(Entity src);
  Entity find(std::string_view name);
  Entity find(uint64_t uuid);
  void set_parent(Entity child, Entity parent);
  void destroy(Entity e);
  void clear_entities();
  void clear();

  template <typename... Ts>
  auto view() {
    return registry.view<Ts...>();
  }

  template <typename... Ts>
  auto view() const {
    return registry.view<Ts...>();
  }

  // gpu lifecycle (idempotent: only touches resources not yet on device)
  void sync_gpu(const ResourceManager& manager,
                const HotExec& hotExec,
                GlobalDescriptorSet& descSet);
  void destroy_gpu(const ResourceManager& manager,
                   GlobalDescriptorSet& descSet);

  // resolve scene-local image index to bindless descriptor slot
  uint32_t tex_id(uint32_t imageIdx) const {
    if (imageIdx >= imageTexIds.size()) return INVALID_INDEX;
    return imageTexIds[imageIdx];
  }

 private:
  uint64_t next_uuid();
  void unlink_from_parent(entt::entity child);
  Entity duplicate_subtree(
      entt::entity src,
      entt::entity newParent,
      std::vector<std::pair<entt::entity, entt::entity>>& remap);

  uint64_t m_uuidCounter = 1;
  std::unordered_map<uint64_t, entt::entity> m_uuidMap;
};

}  // namespace xev

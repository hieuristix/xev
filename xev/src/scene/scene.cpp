#include <xev/global_descriptor_set.h>
#include <xev/hot_exec.h>
#include <xev/logger.h>
#include <xev/resource/arena.h>
#include <xev/resource_manager.h>
#include <xev/scene/scene.h>

namespace xev {

uint64_t Scene::next_uuid() {
  return {};
}

Entity Scene::create(std::string_view name, uint64_t uuid) {
  return {};
}

void Scene::unlink_from_parent(entt::entity child) {}

void Scene::set_parent(Entity child, Entity parent) {}

void Scene::destroy(Entity e) {}

void Scene::clear() {}

Entity Scene::duplicate_subtree(
    entt::entity src,
    entt::entity newParent,
    std::vector<std::pair<entt::entity, entt::entity>>& remap) {
  return {};
}

Entity Scene::duplicate(Entity src) {
  return {};
}

Entity Scene::find(std::string_view name) {
  return {};
}

Entity Scene::find(uint64_t uuid) {
  return {};
}

void Scene::sync_gpu(const ResourceManager& manager,
                     const HotExec& hotExec,
                     GlobalDescriptorSet& descSet) {}

void Scene::destroy_gpu(const ResourceManager& manager,
                        GlobalDescriptorSet& descSet) {}

}  // namespace xev

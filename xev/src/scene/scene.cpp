#include <xev/global_descriptor_set.h>
#include <xev/hot_exec.h>
#include <xev/logger.h>
#include <xev/resource/arena.h>
#include <xev/resource_manager.h>
#include <xev/scene/scene.h>

namespace xev {
namespace {

constexpr uint64_t align_up(uint64_t v, uint64_t align) {
  return (v + align - 1) & ~(align - 1);
}

}  // namespace

uint64_t Scene::next_uuid() {
  return m_uuidCounter++;
}

Entity Scene::create(std::string_view name, uint64_t uuid) {
  entt::entity e    = registry.create();
  uint64_t assigned = (uuid != 0) ? uuid : next_uuid();
  if (assigned >= m_uuidCounter) m_uuidCounter = assigned + 1;

  registry.emplace<Id>(e, assigned);
  registry.emplace<Name>(e, std::string(name));
  registry.emplace<Transform>(e);
  registry.emplace<Hierarchy>(e);
  m_uuidMap[assigned] = e;
  return Entity{e, &registry};
}

void Scene::unlink_from_parent(entt::entity child) {
  auto& ch = registry.get<Hierarchy>(child);
  if (ch.parent == entt::null) return;

  auto& ph = registry.get<Hierarchy>(ch.parent);
  if (ph.firstChild == child) ph.firstChild = ch.nextSibling;
  if (ch.prevSibling != entt::null)
    registry.get<Hierarchy>(ch.prevSibling).nextSibling = ch.nextSibling;
  if (ch.nextSibling != entt::null)
    registry.get<Hierarchy>(ch.nextSibling).prevSibling = ch.prevSibling;

  ch.parent      = entt::null;
  ch.prevSibling = entt::null;
  ch.nextSibling = entt::null;
}

void Scene::set_parent(Entity child, Entity parent) {
  if (!child.valid()) return;
  if (parent.valid() && child.id == parent.id) return;

  unlink_from_parent(child.id);
  if (!parent.valid()) return;

  auto& ch = registry.get<Hierarchy>(child.id);
  auto& ph = registry.get<Hierarchy>(parent.id);

  ch.parent      = parent.id;
  ch.nextSibling = ph.firstChild;
  if (ph.firstChild != entt::null)
    registry.get<Hierarchy>(ph.firstChild).prevSibling = child.id;
  ph.firstChild = child.id;
}

void Scene::destroy(Entity e) {
  if (!e.valid()) return;
  unlink_from_parent(e.id);

  std::vector<entt::entity> stack{e.id};
  while (!stack.empty()) {
    entt::entity cur = stack.back();
    stack.pop_back();
    if (!registry.valid(cur)) continue;

    entt::entity child = registry.get<Hierarchy>(cur).firstChild;
    while (child != entt::null) {
      entt::entity next = registry.get<Hierarchy>(child).nextSibling;
      stack.push_back(child);
      child = next;
    }
    m_uuidMap.erase(registry.get<Id>(cur).uuid);
    registry.destroy(cur);
  }
}

void Scene::clear_entities() {
  registry.clear();
  m_uuidMap.clear();
  m_uuidCounter = 1;
}

void Scene::clear() {
  clear_entities();
  meshes.clear();
  materials.clear();
  images.clear();
  imageTexIds.clear();
  skeletons.clear();
  actions.clear();

  env        = Environment{};
  active_cam = Camera{};
  materialsVersion++;
}

Entity Scene::duplicate_subtree(
    entt::entity src,
    entt::entity newParent,
    std::vector<std::pair<entt::entity, entt::entity>>& remap) {
  const auto& srcName = registry.get<Name>(src).value;

  Entity dst      = create(srcName);
  dst.transform() = registry.get<Transform>(src);
  remap.emplace_back(src, dst.id);

  if (auto* mr = registry.try_get<MeshRef>(src)) dst.add<MeshRef>(*mr);
  if (auto* an = registry.try_get<Animator>(src)) dst.add<Animator>(*an);
  if (auto* li = registry.try_get<Light>(src)) dst.add<Light>(*li);
  if (auto* ca = registry.try_get<CameraComp>(src)) dst.add<CameraComp>(*ca);
  if (registry.all_of<FuncPoint>(src)) dst.add<FuncPoint>();
  if (auto* tr = registry.try_get<Trigger>(src)) dst.add<Trigger>(*tr);

  if (newParent != entt::null) set_parent(dst, Entity{newParent, &registry});

  entt::entity child = registry.get<Hierarchy>(src).firstChild;
  while (child != entt::null) {
    duplicate_subtree(child, dst.id, remap);
    child = registry.get<Hierarchy>(child).nextSibling;
  }
  return dst;
}

Entity Scene::duplicate(Entity src) {
  if (!src.valid()) return {};
  entt::entity parent = registry.get<Hierarchy>(src.id).parent;

  std::vector<std::pair<entt::entity, entt::entity>> remap;
  Entity root = duplicate_subtree(src.id, parent, remap);

  // remap internal animator links across the entire duplicated subtree
  for (const auto& [oldId, newId] : remap) {
    auto* mr = registry.try_get<MeshRef>(newId);
    if (!mr || mr->animator == entt::null) continue;
    for (const auto& [srcId, dstId] : remap) {
      if (mr->animator == srcId) {
        mr->animator = dstId;
        break;
      }
    }
  }
  return root;
}

Entity Scene::find(std::string_view name) {
  for (auto [e, n] : registry.view<Name>().each()) {
    if (n.value == name) return Entity{e, &registry};
  }
  return {};
}

Entity Scene::find(uint64_t uuid) {
  auto it = m_uuidMap.find(uuid);
  if (it == m_uuidMap.end() || !registry.valid(it->second)) return {};
  return Entity{it->second, &registry};
}

void Scene::sync_gpu(const ResourceManager& manager,
                     const HotExec& hotExec,
                     GlobalDescriptorSet& descSet) {
  if (imageTexIds.size() < images.size()) {
    imageTexIds.resize(images.size(), INVALID_INDEX);
  }

  // allocate pending device resources and compute total staging arena size
  std::vector<uint32_t> pendingMeshes;
  std::vector<uint32_t> pendingImages;
  uint64_t totalBytes = 0;

  for (uint32_t i = 0; i < meshes.size(); ++i) {
    if (meshes[i].on_device()) continue;
    meshes[i].alloc(manager);
    if (meshes[i].on_device()) {
      pendingMeshes.push_back(i);
      totalBytes += meshes[i].staging_size();
    }
  }

  for (uint32_t i = 0; i < images.size(); ++i) {
    auto& img = images[i];
    if (img.on_device() || img.width == 0 || img.height == 0) continue;
    manager.alloc(img);
    pendingImages.push_back(i);
    totalBytes = align_up(totalBytes, 16) +
                 static_cast<uint64_t>(img.width) * img.height * 4;
  }

  if (totalBytes == 0) return;

  // single staging arena and single gpu submit for all pending uploads
  Arena staging{totalBytes, VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
                VMA_MEMORY_USAGE_AUTO};
  manager.alloc(staging);

  hotExec.run([&](const VkCommandBuffer cmdbuf) {
    for (uint32_t idx : pendingMeshes) {
      meshes[idx].record_upload(cmdbuf, staging);
    }

    for (uint32_t idx : pendingImages) {
      auto& img = images[idx];

      const uint64_t alignedOff = align_up(staging.ptr, 16);
      staging.set_ptr(alignedOff);

      const uint64_t imgSize =
          static_cast<uint64_t>(img.width) * img.height * 4;
      staging.write(img.host_data.data(), imgSize);

      img.layout = VK_IMAGE_LAYOUT_UNDEFINED;
      img.update_layout(cmdbuf, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);

      VkBufferImageCopy reg = {
          .bufferOffset      = alignedOff,
          .bufferRowLength   = 0,
          .bufferImageHeight = 0,
          .imageSubresource  = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1},
          .imageOffset       = {0, 0, 0},
          .imageExtent       = {img.width, img.height, 1},
      };
      vkCmdCopyBufferToImage(cmdbuf, staging.buf.buffer, img.image,
                             VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &reg);
      img.update_layout(cmdbuf, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    }
  });

  manager.free(staging);

  if (!pendingImages.empty()) {
    for (uint32_t idx : pendingImages) {
      imageTexIds[idx] = descSet.set(images[idx]);
    }
    materialsVersion++;
  }
}

void Scene::destroy_gpu(const ResourceManager& manager,
                        GlobalDescriptorSet& descSet) {
  for (uint32_t i = 0; i < images.size(); ++i) {
    if (i < imageTexIds.size() && imageTexIds[i] != INVALID_INDEX) {
      descSet.unset_texture(imageTexIds[i]);
      imageTexIds[i] = INVALID_INDEX;
    }
    if (images[i].on_device()) manager.free(images[i]);
  }

  for (auto& mesh : meshes) {
    if (mesh.on_device()) mesh.free(manager);
  }
}

}  // namespace xev

#pragma once
#include <cstdint>
#include <glm/glm.hpp>
#include <vector>

#include <xev/geometry/aabb.h>
#include <xev/geometry/sphere.h>
#include <xev/logger.h>
#include <xev/resource/buffer.h>
#include <xev/resource/resource.h>

namespace xev {

struct Arena;
struct ResourceManager;
struct HotExec;

struct Mesh : public Resource {
  struct Vertex {
    glm::vec3 position;
    glm::vec3 normal;
    glm::vec2 uv;
  };

  Mesh() = default;
  Mesh(std::vector<Vertex> vertices,
       std::vector<glm::uvec3> faces,
       std::vector<glm::uvec4> boneIndices = {},
       std::vector<glm::vec4> boneWeights  = {});

  VkDeviceAddress get_vert_addr() const;
#ifdef XEV_DEV
  VkDeviceAddress get_face_addr() const;
#else
  VkBuffer get_face_buffer() const { return m_bufFace.buffer; }
#endif
  uint32_t get_face_count() const;
  uint32_t get_vertex_count() const;

  bool is_skinned() const { return !m_boneIndices.empty(); }

  VkDeviceAddress get_bone_indices_addr() const;
  VkDeviceAddress get_bone_weights_addr() const;

  uint64_t size_device() const override;
  bool on_device() const override;
  uint64_t staging_size() const;
  void alloc(const ResourceManager& manager);
  void free(const ResourceManager& manager);
  void record_upload(VkCommandBuffer cmdbuf, Arena& staging) const;
  void upload(const ResourceManager& manager, const HotExec& hot_exec);

  // bounding structure queries
  bool has_bs() const { return m_has_bs; }

  void get_bs(Sphere& sphere) const;
  void compute_bs();

  bool has_aabb() const { return m_has_aabb; }

  void get_aabb(AABB& aabb) const;
  void compute_aabb();

  constexpr static auto serialize(auto& archive, auto& self) {
    return archive(self.m_faces, self.m_vertices, self.m_boneIndices,
                   self.m_boneWeights);
  }

 private:
  bool m_has_bs   = false;
  bool m_has_aabb = false;
  Sphere m_bs;
  AABB m_aabb;
  bool m_on_device = false;

  // on device faces
  Buffer m_bufFace{
#ifdef XEV_DEV
      VK_BUFFER_USAGE_INDEX_BUFFER_BIT | VK_BUFFER_USAGE_STORAGE_BUFFER_BIT |
          VK_BUFFER_USAGE_TRANSFER_DST_BIT |
          VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT,
#else
      VK_BUFFER_USAGE_INDEX_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
#endif
      VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE};

  // on device vertices
  Buffer m_bufVert{VK_BUFFER_USAGE_STORAGE_BUFFER_BIT |
                       VK_BUFFER_USAGE_TRANSFER_DST_BIT |
                       VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT,
                   VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE};

  // on device bone idx and weight vertex data
  Buffer m_bufBoneWeights{VK_BUFFER_USAGE_STORAGE_BUFFER_BIT |
                              VK_BUFFER_USAGE_TRANSFER_DST_BIT |
                              VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT,
                          VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE};
  Buffer m_bufBoneIndices{VK_BUFFER_USAGE_STORAGE_BUFFER_BIT |
                              VK_BUFFER_USAGE_TRANSFER_DST_BIT |
                              VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT,
                          VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE};

  // host data (interleaved vertices ready for direct staging copy)
  std::vector<glm::uvec3> m_faces;
  std::vector<Vertex> m_vertices;
  std::vector<glm::uvec4> m_boneIndices;
  std::vector<glm::vec4> m_boneWeights;
};

}  // namespace xev

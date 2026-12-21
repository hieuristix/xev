#pragma once
#include <filesystem>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
#include <string>
#include <vector>

#include <xev/frame_context.h>
#include <xev/geometry/aabb.h>
#include <xev/geometry/sphere.h>
#include <xev/logger.h>
#include <xev/resource/buffer.h>
#include <xev/resource/buffer_array.h>
#include <xev/resource/resource.h>

namespace xev {

struct ResourceManager;
struct HotExec;

#ifdef XEV_DEV
enum struct WireframeMode : uint32_t {
  NONE = 0,
  OVERLAY = 1,
  ONLY = 2,
};
#endif

struct Mesh : public Resource {
  struct Vertex {
    glm::vec3 position;
    glm::vec3 normal;
    glm::vec2 uv;
  };

  Mesh() = default;
  Mesh(std::string name,
       glm::mat4 model_mat,
       uint32_t mat_id,
       std::vector<glm::vec3> positions,
       std::vector<glm::vec3> normals,
       std::vector<glm::vec2> uvs,
       std::vector<glm::uvec3> faces,
       std::vector<glm::uvec4> boneIndices = {},
       std::vector<glm::vec4> boneWeights = {});

  const std::string& get_name() const;
  glm::mat4 get_model_mat() const;
  void set_model_mat(const glm::mat4& mat) { m_model_mat = mat; }
  VkDeviceAddress get_vert_addr() const;
#ifdef XEV_DEV
  VkDeviceAddress get_face_addr() const;
#endif
  uint32_t get_material_id() const;
  uint32_t get_face_count() const;
  uint32_t get_vertex_count() const;

  bool is_skinned() const { return !m_boneIndices.empty(); }
  VkDeviceAddress get_bone_indices_addr() const;
  VkDeviceAddress get_bone_weights_addr() const;
  VkDeviceAddress get_skinned_vert_addr(uint32_t frameIdx = 0) const;

  uint64_t size_device() const override;
  bool on_device() const override;
  void alloc(const ResourceManager& manager);
  void free(const ResourceManager& manager);
  void upload(const ResourceManager& manager, const HotExec& hot_exec);

  void bind(const VkCommandBuffer& cmdbuf, VkDeviceAddress& address) const;

  // bounding structure queries
  bool has_bs() const { return m_has_bs; }
  void get_bs(Sphere& sphere) const;
  void compute_bs();
  bool has_aabb() const { return m_has_aabb; }
  void get_aabb(AABB& aabb) const;
  void compute_aabb();

  constexpr static auto serialize(auto& archive, auto& self) {
    return archive(self.skinId, self.isVisible, self.m_name, self.m_model_mat,
                   self.m_mat_id, self.m_faces, self.m_positions,
                   self.m_normals, self.m_uvs, self.m_boneIndices,
                   self.m_boneWeights);
  }

  int skinId{-1};
  bool isVisible{true};
#ifdef XEV_DEV
  WireframeMode wireframeMode{WireframeMode::NONE};
#endif

 private:
  bool m_has_bs = false;
  bool m_has_aabb = false;
  Sphere m_bs;
  AABB m_aabb;
  bool m_on_device = false;
  std::string m_name;
  glm::mat4 m_model_mat{1.0f};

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

  // on device output vertex data from skinning compute
  BufferArray m_bufArrSkinnedVert{FrameContext::MAX_IN_FLIGHT,
                                  VK_BUFFER_USAGE_STORAGE_BUFFER_BIT |
                                      VK_BUFFER_USAGE_TRANSFER_DST_BIT |
                                      VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT,
                                  VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE};

  // host data
  std::vector<glm::uvec3> m_faces;
  std::vector<glm::vec3> m_positions;
  std::vector<glm::vec3> m_normals;
  std::vector<glm::vec2> m_uvs;
  uint32_t m_mat_id;

  std::vector<glm::uvec4> m_boneIndices;
  std::vector<glm::vec4> m_boneWeights;
};

}  // namespace xev

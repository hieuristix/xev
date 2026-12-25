#include <xev/hot_exec.h>
#include <xev/logger.h>
#include <xev/resource/arena.h>
#include <xev/resource/mesh.h>
#include <xev/resource_manager.h>

namespace xev {

Mesh::Mesh(std::vector<Vertex> vertices,
           std::vector<glm::uvec3> faces,
           std::vector<glm::uvec4> boneIndices,
           std::vector<glm::vec4> boneWeights)
    : m_faces(std::move(faces)),
      m_vertices(std::move(vertices)),
      m_boneIndices(std::move(boneIndices)),
      m_boneWeights(std::move(boneWeights)) {}

uint32_t Mesh::get_face_count() const {
  return static_cast<uint32_t>(m_faces.size());
}

uint32_t Mesh::get_vertex_count() const {
  return static_cast<uint32_t>(m_vertices.size());
}

VkDeviceAddress Mesh::get_vert_addr() const {
  return m_bufVert.addr;
}

#ifdef XEV_DEV
VkDeviceAddress Mesh::get_face_addr() const {
  return m_bufFace.addr;
}
#endif

VkDeviceAddress Mesh::get_bone_indices_addr() const {
  return m_bufBoneIndices.addr;
}

VkDeviceAddress Mesh::get_bone_weights_addr() const {
  return m_bufBoneWeights.addr;
}

uint64_t Mesh::staging_size() const {
  uint64_t size = m_bufFace.size + m_bufVert.size;
  if (is_skinned()) size += m_bufBoneIndices.size + m_bufBoneWeights.size;
  return size;
}

void Mesh::alloc(const ResourceManager& manager) {
  if (m_on_device) {
    XEV_WARN("Mesh already on GPU, skipping reserve");
    return;
  }

  if (m_faces.empty() || m_vertices.empty()) {
    XEV_WARN("Empty mesh cannot be allocated on GPU");
    return;
  }

  // face (index) buffer
  m_bufFace.set_size(sizeof(glm::uvec3) * m_faces.size());
  manager.alloc(m_bufFace);

  // vertex buffer
  m_bufVert.set_size(m_vertices.size() * sizeof(Vertex));
  manager.alloc(m_bufVert);

  if (is_skinned()) {
    // palette
    m_bufBoneIndices.set_size(m_boneIndices.size() * sizeof(glm::uvec4));
    manager.alloc(m_bufBoneIndices);
    m_bufBoneWeights.set_size(m_boneWeights.size() * sizeof(glm::vec4));
    manager.alloc(m_bufBoneWeights);
  }

  m_on_device = true;
  XEV_INFO("Mesh reserved on GPU ({} verts, {} faces)", m_vertices.size(),
           m_faces.size());
}

void Mesh::record_upload(VkCommandBuffer cmdbuf, Arena& staging) const {
  XEV_ASSERT(m_bufFace.on_device() && m_bufVert.on_device());

  const uint64_t faceOff = staging.ptr;
  staging.write(m_faces.data(), m_bufFace.size);

  const uint64_t vertOff = staging.ptr;
  staging.write(m_vertices.data(), m_bufVert.size);

  const VkBufferCopy faceReg = {
      .srcOffset = faceOff,
      .dstOffset = 0,
      .size      = m_bufFace.size,
  };
  const VkBufferCopy vertReg = {
      .srcOffset = vertOff,
      .dstOffset = 0,
      .size      = m_bufVert.size,
  };

  vkCmdCopyBuffer(cmdbuf, staging.buf.buffer, m_bufFace.buffer, 1, &faceReg);
  vkCmdCopyBuffer(cmdbuf, staging.buf.buffer, m_bufVert.buffer, 1, &vertReg);

  if (is_skinned()) {
    const uint64_t idxOff = staging.ptr;
    staging.write(m_boneIndices.data(), m_bufBoneIndices.size);

    const uint64_t wgtOff = staging.ptr;
    staging.write(m_boneWeights.data(), m_bufBoneWeights.size);

    const VkBufferCopy indicesReg = {
        .srcOffset = idxOff,
        .dstOffset = 0,
        .size      = m_bufBoneIndices.size,
    };
    const VkBufferCopy weightsReg = {
        .srcOffset = wgtOff,
        .dstOffset = 0,
        .size      = m_bufBoneWeights.size,
    };

    vkCmdCopyBuffer(cmdbuf, staging.buf.buffer, m_bufBoneIndices.buffer, 1,
                    &indicesReg);
    vkCmdCopyBuffer(cmdbuf, staging.buf.buffer, m_bufBoneWeights.buffer, 1,
                    &weightsReg);
  }
}

void Mesh::upload(const ResourceManager& manager, const HotExec& hot_exec) {
  Arena staging{staging_size(), VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
                VMA_MEMORY_USAGE_AUTO};
  manager.alloc(staging);

  hot_exec.run(
      [&](const VkCommandBuffer cmdbuf) { record_upload(cmdbuf, staging); });

  manager.free(staging);
}

bool Mesh::on_device() const {
  return m_on_device;
}

void Mesh::free(const ResourceManager& manager) {
  manager.free(m_bufFace);
  manager.free(m_bufVert);
  if (is_skinned()) {
    manager.free(m_bufBoneIndices);
    manager.free(m_bufBoneWeights);
  }
  m_on_device = false;
}

uint64_t Mesh::size_device() const {
  uint32_t size = m_bufVert.size_device() + m_bufFace.size_device();
  if (is_skinned()) {
    size += m_bufBoneIndices.size_device() + m_bufBoneWeights.size_device();
  }
  return size;
}

void Mesh::get_bs(Sphere& bs) const {
  bs = m_bs;
}

void Mesh::compute_bs() {
  XEV_ERROR("NOT IMPLEMENTED");
  m_has_bs = true;
}

void Mesh::get_aabb(AABB& aabb) const {
  aabb = m_aabb;
}

void Mesh::compute_aabb() {
  XEV_ERROR("NOT IMPLEMENTED");
  m_has_aabb = true;
}

}  // namespace xev

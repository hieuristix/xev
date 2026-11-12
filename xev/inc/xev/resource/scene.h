#pragma once

#include <glm/glm.hpp>
#include <queue>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include <xev/animation/action.h>
#include <xev/animation/puppet.h>
#include <xev/animation/skeleton.h>
#include <xev/camera.h>
#include <xev/frame_context.h>
#include <xev/gameplay/funcpoint.h>
#include <xev/global_descriptor_set.h>
#include <xev/resource/image.h>
#include <xev/resource/light.h>
#include <xev/resource/material.h>
#include <xev/resource/mesh.h>
#include <xev/resource/resource.h>
#include <xev/resource/sampler.h>
#include <xev/scene_buffer.h>

namespace tinygltf {
struct Model;
struct Node;
struct Material;
struct Image;
}  // namespace tinygltf

namespace xev {

struct Backend;
struct FileSystem;

constexpr std::array<char, 4> XBSCENE_MAGIC = {'X', 'B', 'S', 'C'};
constexpr uint32_t XBSCENE_VERSION = 1;

struct Scene : public Resource {
  Scene();
  void destroy(const ResourceManager& manager);

  void load_gltf(const FileSystem& fileSys,
                 std::string_view filepath,
                 uint32_t idxOffset_ = 0);
  void load_anim_metadata(const FileSystem& fileSys, std::string_view filepath);
  void save_bin(const std::filesystem::path& outFile);
  void load_bin(const std::filesystem::path& inFile);

  void create_test_triangle();

  uint64_t size_device() const override;
  bool on_device() const override;

  void alloc(const ResourceManager& manager);
  void free(const ResourceManager& manager);

  Camera active_cam;
  SceneBuffer scene_buffer;
  std::vector<Mesh> meshes;
  std::vector<Image> images;
  std::vector<Light> lights;
  std::vector<Material> materials;
  std::vector<FuncPoint> funcPoints;
  uint32_t idxOffset{0};

  std::vector<Puppet> puppets;
  std::vector<Action> actions;
  std::vector<Skeleton> skeletons;
#ifdef XEVDEBUG
  std::unordered_map<uint32_t, std::string> debugNames;
#endif

  std::vector<Camera> cameras;

  Buffer bufScene{VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT |
                  VK_BUFFER_USAGE_TRANSFER_DST_BIT |
                  VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT};
  Buffer bufLights{VK_BUFFER_USAGE_STORAGE_BUFFER_BIT |
                   VK_BUFFER_USAGE_TRANSFER_DST_BIT |
                   VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT};
  Buffer bufMaterials{VK_BUFFER_USAGE_STORAGE_BUFFER_BIT |
                      VK_BUFFER_USAGE_TRANSFER_DST_BIT |
                      VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT};
  BufferArray bufArrSkeletons{FrameContext::MAX_IN_FLIGHT,
                              VK_BUFFER_USAGE_STORAGE_BUFFER_BIT |
                                  VK_BUFFER_USAGE_TRANSFER_DST_BIT |
                                  VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT};

  void upload(const ResourceManager& manager, const HotExec& hot_exec);
  void upload_meshes(const ResourceManager& manager, const HotExec& hot_exec);
  void upload_images(const ResourceManager& manager, const HotExec& hot_exec);
  void upload_lights(const ResourceManager& manager, const HotExec& hot_exec);
  void upload_materials(const ResourceManager& manager,
                        const HotExec& hot_exec);
  void upload_scene(const ResourceManager& manager, const HotExec& hot_exec);

  void bind(const GlobalDescriptorSet& desc_set);
  void bind(const GlobalDescriptorSet& desc_set, uint32_t startIdx);

  constexpr static auto serialize(auto& archive, auto& self) {
    return archive(self.active_cam, self.cameras, self.scene_buffer,
                   self.meshes, self.images, self.lights, self.materials,
                   self.funcPoints, self.puppets, self.actions, self.skeletons);
  }

 private:
  void parse_mesh(std::vector<Mesh>& out_meshes,
                  const tinygltf::Model& model,
                  const tinygltf::Node& node,
                  const glm::mat4& model_mat) const;
  void parse_animation(const tinygltf::Model& model);
};

}  // namespace xev

#pragma once
#include <xev/resource/buffer_array.h>
#include <xev/resource/sampler.h>
#include <xev/vma.h>
#include <xev/volk.h>
#include <string>
#include <vector>

namespace xev {

struct Device;
struct Buffer;
struct Arena;
struct Image;
struct HotExec;
struct FileSystem;

struct ResourceManager {
  ResourceManager(const Device& device);
  ~ResourceManager();

  ResourceManager(const ResourceManager&) = delete;
  ResourceManager& operator=(const ResourceManager&) = delete;
  ResourceManager(ResourceManager&&) = default;
  ResourceManager& operator=(ResourceManager&&) = delete;

  void alloc(Image& img) const;
  void free(Image& img) const;
  void load(Image& img, const FileSystem& fileSys, std::string path) const;
  void upload(const HotExec& hotExec,
              const std::vector<Buffer>& dsts,
              const std::vector<void*>& srcs,
              const std::vector<uint64_t>& sizes) const;

  void alloc(Buffer& buf) const;
  void free(Buffer& buf) const;

  void alloc(Arena& arena) const;
  void free(Arena& arena) const;

  void alloc(BufferArray& bufArray) const;
  void free(BufferArray& bufArray) const;

  void alloc(Sampler& sampler) const;
  void free(Sampler& sampler) const;

 private:
  VkDevice m_device{VK_NULL_HANDLE};
  VmaAllocator m_allocator{nullptr};

  void init_allocator(const Device& device);
};

}  // namespace xev

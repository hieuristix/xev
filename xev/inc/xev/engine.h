#pragma once
#include <xev/volk.h>
#include <cassert>
#include <cstdlib>
#include <memory>
#include <utility>
#include <vector>

struct SDL_Window;

namespace xev {

struct Image;
struct Device;
struct Swapchain;
struct ResourceManager;
struct PipelineManager;
struct GlobalDescriptorSet;
struct FrameContext;
struct FileSystem;
struct HotExec;

struct Engine {
 private:
  // this is similar to type_index<T> used in EnTT
  using ExtPtr = std::unique_ptr<void, void (*)(void*)>;
  struct ExtEntry {
    const void* id;
    ExtPtr ptr;
  };
  template <typename T>
  static const void* ext_id() {
    static const char tag = 0;
    return &tag;
  }
  template <typename T>
  static void destroy_ext(void* p) {
    delete static_cast<T*>(p);
  }

  std::unique_ptr<Device> m_device;

 public:
  Engine();
  Engine(SDL_Window* window);
  ~Engine();
  Engine(const Engine&) = delete;
  Engine& operator=(const Engine&) = delete;
  Engine(Engine&&);
  Engine& operator=(Engine&&);

  std::unique_ptr<FileSystem> fileSys;
  std::unique_ptr<ResourceManager> resourceManager;
  std::unique_ptr<Swapchain> swapchain;
  std::unique_ptr<PipelineManager> pipelineManager;
  std::unique_ptr<GlobalDescriptorSet> globalDescriptorSet;
  std::unique_ptr<FrameContext> frameContext;
  std::unique_ptr<HotExec> hotExec;

  template <typename T, typename... Args>
  T& add_ext(Args&&... args) {
    auto* raw = new T(*m_device, std::forward<Args>(args)...);
    ExtPtr ext(raw, &destroy_ext<T>);
    m_extensions.push_back({ext_id<T>(), std::move(ext)});
    return *raw;
  }

  template <typename T>
  T& get_ext() const {
    const void* id = ext_id<T>();
    for (const auto& e : m_extensions)
      if (e.id == id) return *static_cast<T*>(e.ptr.get());
    assert(false && "[engine] extension not registered!");
    std::abort();
  }

  void wait_idle() const;

  void submit_and_show(VkCommandBuffer cmd, const Image& image);

 private:
  std::vector<ExtEntry> m_extensions;
};

}  // namespace xev

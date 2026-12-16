#pragma once
#include <xev/resource/image.h>
#include <vector>

namespace xev {

enum struct TaskResourceFlag : uint8_t {
  WRITE_COLOR_ATTACHMENT,
  WRITE_DEPTH_ATTACHMENT,
  WRITE_COMPUTE,
  READ_SHADER,
  READ_VERTEX_BUFFER,
  TRANSFER_SRC,
  TRANSFER_DST,
  PRESENT,
};

struct TaskResource {
  uint32_t id;
  TaskResourceFlag flag;
};

constexpr uint32_t INVALID_TASK_RESOURCE = ~0u;

struct TaskGraph {
  TaskGraph() = default;
  ~TaskGraph() = default;

  enum struct OptimizationFlag : uint8_t {
    NONE,     // nullop
    STANDARD, // this only contain the culling
    ALL,      // every optimization
  };

  struct ImageNode {
    const Image* image{nullptr};
    Color4<float> clearColor{};
    bool shouldClear;
    bool writtenThisFrame{false};
    ResourceState state{};
    uint32_t refCount{0};
  };

  struct Task {
    bool isNotRendering{false};
    bool hasSideAffect{false};
    std::vector<TaskResource> reads;
    std::vector<TaskResource> writes;
  };

  // Track an image
  // IMPORTANT: for a valid task graph, please track all the images
  // before tracking any pass that depends on those images.
  TaskResource track_image(
      const Image& img,
      Color4<float> clearColor = {0.0, 0.0, 0.0, 0.0},
      VkImageLayout initialLayout = VK_IMAGE_LAYOUT_UNDEFINED);

  // Track a render / compute pass with its resources
  void track_task(std::vector<TaskResource> resource);

  // Reset all tracking of resources and passes
  void clear();

  // Optimize the graph,
  void compile();

  // Run the final graph
  void dispatch();

 private:
  std::vector<ImageNode> m_images;
  std::vector<Task> m_tasks;
};

}  // namespace xev

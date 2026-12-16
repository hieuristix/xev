#pragma once
#include <xev/resource/image.h>
#include <functional>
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

enum struct OptimizationFlag : uint8_t {
  STANDARD,
};

struct TaskResource {
  uint32_t id;
  TaskResourceFlag flag;
};

struct TaskGraph {
  TaskGraph() = default;
  ~TaskGraph() = default;

  enum struct OptimizationFlag : uint8_t {
    NONE,      // nullop
    STANDARD,  // this only contain the culling
    ALL,       // every optimization
  };

  struct Image {
    const Image* image{nullptr};
    Color4<float> clearColor{};
    bool shouldClear{true};
    VkImageLayout initLayout{VK_IMAGE_LAYOUT_UNDEFINED};
  };

  struct Task {
    bool isNotRendering{false};
    bool hasSideEffect{false};
    std::vector<TaskResource> reads;
    std::vector<TaskResource> writes;
    std::function<void(VkCommandBuffer)> dispatch;
  };

  struct Op {
    uint32_t taskIdx{0};
    VkExtent2D extent{};
    VkRenderingAttachmentInfo colorAtt{};
    VkRenderingAttachmentInfo depthAtt{};
    bool endRendering{false};
    std::vector<VkImageMemoryBarrier2> barriers;
  };

  // Track an image
  // IMPORTANT: for a valid task graph, please track all the images
  // before tracking any pass that depends on those images.
  uint32_t track_image(
      const Image& img,
      Color4<float> clearColor = {0.0, 0.0, 0.0, 1.0},
      bool shouldClear = true,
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
  std::vector<Image> m_images;
  std::vector<Task> m_tasks;
  std::vector<Op> m_ops;
};

}  // namespace xev

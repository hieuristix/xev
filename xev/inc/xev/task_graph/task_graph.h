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
    const xev::Image* image{nullptr};
    Color4<float> clearColor{};
    bool shouldClear{true};
    VkImageLayout initLayout{VK_IMAGE_LAYOUT_UNDEFINED};
  };

  struct Task {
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
      const xev::Image& img,
      Color4<float> clearColor = {0.0, 0.0, 0.0, 1.0},
      bool shouldClear = true,
      VkImageLayout initLayout = VK_IMAGE_LAYOUT_UNDEFINED);

  // Track a render / compute pass with its resources
  void track_task(std::vector<TaskResource> reads,
                  std::vector<TaskResource> writes,
                  std::function<void(VkCommandBuffer)> dispatch,
                  bool hasSideEffect = false);

  // Reset all tracking of resources and passes
  void clear();

  // Optimize the graph,
  void compile(OptimizationFlag flag = OptimizationFlag::STANDARD);

  // Run the final graph
  void dispatch(VkCommandBuffer cmdbuf) const;

 private:
  std::vector<Image> m_images;
  std::vector<Task> m_tasks;
  std::vector<Op> m_ops;
};

}  // namespace xev

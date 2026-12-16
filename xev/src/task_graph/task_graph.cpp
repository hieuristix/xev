#include <xev/task_graph/task_graph.h>

namespace xev {
namespace {
constexpr uint32_t INVALID_ID = ~0u;

constexpr VkAccessFlags2 WRITE_ACCESS_MASK =
    VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT |
    VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT |
    VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT | VK_ACCESS_2_TRANSFER_WRITE_BIT |
    VK_ACCESS_2_MEMORY_WRITE_BIT;

struct ResourceState {
  VkPipelineStageFlags2 stage{VK_PIPELINE_STAGE_2_TOP_OF_PIPE_BIT};
  VkAccessFlags2 access{VK_ACCESS_2_NONE};
  VkImageLayout layout{VK_IMAGE_LAYOUT_UNDEFINED};
};

struct CompileImage {
  ResourceState state{};
  uint32_t refCount{0};
  uint32_t lastTask{0};
  bool written{false};
};

constexpr std::array<ResourceState, 8> TARGET_STATES = {{
    // WRITE_COLOR_ATTACHMENT
    {VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
     VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT |
         VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT,
     VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL},

    // WRITE_DEPTH_ATTACHMENT
    {VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT |
         VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT,
     VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
     VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL},

    // WRITE_COMPUTE
    {VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
     VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT, VK_IMAGE_LAYOUT_GENERAL},

    // READ_SHADER
    {VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT,
     VK_ACCESS_2_SHADER_SAMPLED_READ_BIT,
     VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},

    // READ_VERTEX_BUFFER
    {VK_PIPELINE_STAGE_2_VERTEX_SHADER_BIT, VK_ACCESS_2_SHADER_READ_BIT,
     VK_IMAGE_LAYOUT_UNDEFINED},

    // TRANSFER_SRC
    {VK_PIPELINE_STAGE_2_BLIT_BIT, VK_ACCESS_2_TRANSFER_READ_BIT,
     VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL},

    // TRANSFER_DST
    {VK_PIPELINE_STAGE_2_BLIT_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT,
     VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL},

    // PRESENT
    {VK_PIPELINE_STAGE_2_BOTTOM_OF_PIPE_BIT, VK_ACCESS_2_NONE,
     VK_IMAGE_LAYOUT_PRESENT_SRC_KHR},
}};

}  // namespace

void TaskGraph::clear() {
  m_images.clear();
  m_tasks.clear();
  m_ops.clear();
}

TaskResource TaskGraph::track_image(const Image& img,
                                    Color4<float> color,
                                    bool shouldClear,
                                    VkImageLayout initLayout) {
  uint32_t id = m_images.size();
  m_images.push_back(
      TaskGraph::Image{&img, clearColor, shouldClear, initLayout});
  return id;
}

void TaskGraph::track_task(bool hasSideEffect,
                           std::vector<TaskResource> reads,
                           std::vector<TaskResource> writes,
                           std::function<void(VkCommandBuffer)> dispatch, ) {
  m_tasks.push_back(TaskGraph::Task{
      .hasSideEffect = hasSideEffect,
      .reads = std::move(reads),
      .writes = std::move(writes),
      .dispatch = std::move(dispatch),
  });
}

void TaskGraph::backward_culling(const vector<CompileImage>& meta,
                                 const vector<bool>& culled) {
  for (const auto& t : m_tasks)
    for (const auto& r : t.reads)
      meta[r.id].refCount++;

  for (size_t i = m_tasks.size(); i >= 0; --i) {
    const auto& task = m_tasks[i];
    bool keep = task.hasSideEffect;

    for (const auto& r : task.reads)
      if (r.flag == TaskResourceFlag::PRESENT) keep = true;

    if (!keep) {
      culled[i] = true;
      for (const auto& r : t.reads)
        if (meta[r.id].refCount > 0) meta[r.id].refCount--;
    }
  }
}

void TaskGraph::compile(TaskGraph::OptimizationFlag flag) {
  const uint32_t numTasks = static_cast<uint32_t>(m_tasks.size());
  m_ops.clear();
  m_ops.reserve(numTasks);

  std::vector<CompileImage> meta(m_images.size());
  for (size_t i = 0; i < m_images.size(); ++i) {
    meta[i].state.layout = m_images[i].initLayout;
  }
  std::vector<bool> culled(numTasks, false);

  // [STANDARD | ALL] step 1: backward culling
  backward_culling(meta, culled);

  // compute lastTask
  for (uint32_t i = 0; i < numTasks; ++i) {
    if (culled[i]) continue;

    for (const auto& r : m_tasks[i].reads)
      meta[r.id].lastTask = std::max(i, meta[r.id].lastTask);

    for (const auto& w : m_tasks[i].writes)
      meta[w.id].lastTask = std::max(i, meta[w.id].lastTask);
  }


}

void TaskGraph::dispatch() {
  ;
}

}  // namespace xev

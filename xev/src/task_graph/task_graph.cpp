#include <xev/task_graph/task_graph.h>
#include <algorithm>
#include <array>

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
     VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT |
         VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_READ_BIT,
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

uint32_t TaskGraph::track_image(const xev::Image& img,
                                Color4<float> clearColor,
                                bool shouldClear,
                                VkImageLayout initLayout) {
  uint32_t id = static_cast<uint32_t>(m_images.size());
  m_images.push_back(
      TaskGraph::Image{&img, clearColor, shouldClear, initLayout});
  return id;
}

void TaskGraph::track_task(std::vector<TaskResource> reads,
                           std::vector<TaskResource> writes,
                           std::function<void(VkCommandBuffer)> dispatch,
                           bool hasSideEffect) {
  m_tasks.push_back(TaskGraph::Task{
      .hasSideEffect = hasSideEffect,
      .reads = std::move(reads),
      .writes = std::move(writes),
      .dispatch = std::move(dispatch),
  });
}

void backward_culling(const std::vector<TaskGraph::Task>& tasks,
                      const std::vector<TaskGraph::Image>& images,
                      std::vector<CompileImage>& meta,
                      std::vector<bool>& culled) {
  for (const auto& t : tasks)
    for (const auto& r : t.reads)
      meta[r.id].refCount++;

  for (int32_t i = static_cast<int32_t>(tasks.size()) - 1; i >= 0; --i) {
    const auto& task = tasks[i];
    bool keep = task.hasSideEffect;

    for (const auto& r : task.reads)
      if (r.flag == TaskResourceFlag::PRESENT) keep = true;

    for (const auto& w : task.writes)
      if (images[w.id].image != nullptr || meta[w.id].refCount > 0) keep = true;

    if (!keep) {
      culled[i] = true;
      for (const auto& r : task.reads)
        if (meta[r.id].refCount > 0) meta[r.id].refCount--;
    }
  }
}

void record_barrier(const TaskResource& res,
                    const std::vector<TaskGraph::Image>& images,
                    std::vector<CompileImage>& meta,
                    std::vector<VkImageMemoryBarrier2>& barriers) {
  auto& m = meta[res.id];
  const ResourceState& target = TARGET_STATES[static_cast<size_t>(res.flag)];
  if (target.layout == VK_IMAGE_LAYOUT_UNDEFINED) return;

  const bool hadWrite = (m.state.access & WRITE_ACCESS_MASK) != 0;
  if (m.state.layout != target.layout || hadWrite) {
    VkImageAspectFlags aspect =
        (res.flag == TaskResourceFlag::WRITE_DEPTH_ATTACHMENT)
            ? VK_IMAGE_ASPECT_DEPTH_BIT
            : VK_IMAGE_ASPECT_COLOR_BIT;

    barriers.push_back(VkImageMemoryBarrier2{
        .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2,
        .srcStageMask = m.state.stage,
        .srcAccessMask = m.state.access,
        .dstStageMask = target.stage,
        .dstAccessMask = target.access,
        .oldLayout = m.state.layout,
        .newLayout = target.layout,
        .image = images[res.id].image->image,
        .subresourceRange = {aspect, 0, 1, 0, 1},
    });
  }
  m.state = target;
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
  if (flag != OptimizationFlag::NONE) {
    backward_culling(m_tasks, m_images, meta, culled);
  }

  // compute lastTask
  for (uint32_t i = 0; i < numTasks; ++i) {
    if (culled[i]) continue;

    for (const auto& r : m_tasks[i].reads)
      meta[r.id].lastTask = std::max(i, meta[r.id].lastTask);

    for (const auto& w : m_tasks[i].writes)
      meta[w.id].lastTask = std::max(i, meta[w.id].lastTask);
  }

  // build the final op for dispatch
  uint32_t prevOpIdx = INVALID_ID;
  uint32_t prevColor = INVALID_ID;
  uint32_t prevDepth = INVALID_ID;

  for (uint32_t i = 0; i < numTasks; ++i) {
    if (culled[i]) continue;
    const auto& task = m_tasks[i];
    Op op{.taskIdx = i};

    uint32_t colorId = INVALID_ID;
    uint32_t depthId = INVALID_ID;
    for (const auto& w : task.writes) {
      if (w.flag == TaskResourceFlag::WRITE_COLOR_ATTACHMENT) colorId = w.id;
      if (w.flag == TaskResourceFlag::WRITE_DEPTH_ATTACHMENT) depthId = w.id;
    }
    const bool isRendering = (colorId != INVALID_ID || depthId != INVALID_ID);

    for (const auto& r : task.reads)
      record_barrier(r, m_images, meta, op.barriers);

    const VkAttachmentStoreOp depthStoreOp =
        (flag == OptimizationFlag::ALL && depthId != INVALID_ID &&
         i == meta[depthId].lastTask)
            ? VK_ATTACHMENT_STORE_OP_DONT_CARE
            : VK_ATTACHMENT_STORE_OP_STORE;

    const bool canMerge = (flag == OptimizationFlag::ALL) && isRendering &&
                          (prevOpIdx != INVALID_ID) && op.barriers.empty() &&
                          (colorId == prevColor) && (depthId == prevDepth);

    if (canMerge) {
      m_ops.back().endRendering = false;
      op.endRendering = true;
      if (depthId != INVALID_ID)
        m_ops[prevOpIdx].depthAtt.storeOp = depthStoreOp;
    } else {
      for (const auto& w : task.writes)
        record_barrier(w, m_images, meta, op.barriers);

      if (colorId != INVALID_ID) {
        const auto& im = m_images[colorId];
        const auto& cc = im.clearColor;

        op.colorAtt = {
            .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
            .imageView = im.image->view,
            .imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
            .loadOp = meta[colorId].written
                          ? VK_ATTACHMENT_LOAD_OP_LOAD
                          : (im.shouldClear ? VK_ATTACHMENT_LOAD_OP_CLEAR
                                            : VK_ATTACHMENT_LOAD_OP_DONT_CARE),
            .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
            .clearValue = {.color = {{cc.r, cc.g, cc.b, cc.a}}},
        };
        op.extent = {im.image->width, im.image->height};
      }

      if (depthId != INVALID_ID) {
        const auto& im = m_images[depthId];
        op.depthAtt = {
            .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
            .imageView = im.image->view,
            .imageLayout = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL,
            .loadOp =
                meta[depthId].written
                    ? VK_ATTACHMENT_LOAD_OP_LOAD
                    : (im.shouldClear ? VK_ATTACHMENT_LOAD_OP_CLEAR
                                      : VK_ATTACHMENT_LOAD_OP_DONT_CARE),
            .storeOp = depthStoreOp,
            .clearValue = {.depthStencil = {1.0f, 0}},
        };
        if (op.extent.width == 0) {
          op.extent = {im.image->width, im.image->height};
        }
      }

      op.endRendering = isRendering;
      prevOpIdx = isRendering ? static_cast<uint32_t>(m_ops.size()) : INVALID_ID;
      prevColor = isRendering ? colorId : INVALID_ID;
      prevDepth = isRendering ? depthId : INVALID_ID;
    }

    for (const auto& w : task.writes)
      meta[w.id].written = true;
    m_ops.push_back(std::move(op));
  }
}

void TaskGraph::dispatch(VkCommandBuffer cmdbuf) const {
  for (const auto& op : m_ops) {
    if (!op.barriers.empty()) {
      VkDependencyInfo dep = {
        .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
        .imageMemoryBarrierCount = static_cast<uint32_t>(op.barriers.size()),
        .pImageMemoryBarriers = op.barriers.data(),
      };

      vkCmdPipelineBarrier2(cmdbuf, &dep);
    }

    const bool hasColor = op.colorAtt.imageView != VK_NULL_HANDLE;
    const bool hasDepth = op.depthAtt.imageView != VK_NULL_HANDLE;
    if (hasColor || hasDepth) {
      VkRenderingInfo info = {
          .sType = VK_STRUCTURE_TYPE_RENDERING_INFO,
          .renderArea = {{0, 0}, op.extent},
          .layerCount = 1,
          .colorAttachmentCount = hasColor ? 1u : 0u,
          .pColorAttachments = hasColor ? &op.colorAtt : nullptr,
          .pDepthAttachment = hasDepth ? &op.depthAtt : nullptr,
      };
      vkCmdBeginRendering(cmdbuf, &info);
    }

    if (m_tasks[op.taskIdx].dispatch) {
      m_tasks[op.taskIdx].dispatch(cmdbuf);
    }

    if (op.endRendering) vkCmdEndRendering(cmdbuf);
  }
}

}  // namespace xev

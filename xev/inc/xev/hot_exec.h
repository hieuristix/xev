#pragma once
#include <xev/volk.h>
#include <functional>

namespace xev {

struct Device;

struct HotExec {
  HotExec(const Device& device);
  ~HotExec();

  HotExec(const HotExec&) = delete;
  HotExec& operator=(const HotExec&) = delete;
  HotExec(HotExec&&) = default;
  HotExec& operator=(HotExec&&) = default;

  void run(std::function<void(const VkCommandBuffer)> callback) const;

 private:
  VkDevice m_device;
  VkQueue m_queue;
  VkFence m_fence;

  VkCommandPool m_pool;
  VkCommandBuffer m_cmdbuf;
};

}  // namespace xev

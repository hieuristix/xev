#pragma once
#include <xev/resource/resource.h>
#include <xev/vma.h>
#include <array>
#include <cstdint>

namespace xev {

struct Backend;

struct BufferArray : Resource {
  BufferArray(uint32_t numBuffer_, VkBufferUsageFlags flags_)
      : numBuffer(numBuffer_), flags(flags_) {}

  BufferArray(uint32_t numBuffer_,
              VkBufferUsageFlags flags_,
              VmaMemoryUsage usage_)
      : numBuffer(numBuffer_), flags(flags_), usage(usage_) {}

  BufferArray(uint32_t numBuffer_,
              uint64_t slotSize_,
              VkBufferUsageFlags flags_,
              VmaMemoryUsage usage_)
      : flags(flags_), usage(usage_), numBuffer(numBuffer_) {
    set_size(slotSize_);
  }

  VkDeviceAddress addr{0};
  VkBuffer buffer{VK_NULL_HANDLE};
  VmaAllocation alloc{VK_NULL_HANDLE};
  VmaAllocationInfo alloc_info{};
  VkBufferUsageFlags flags{0};
  VmaMemoryUsage usage{VMA_MEMORY_USAGE_AUTO};
  uint64_t stride{0};
  uint64_t slotSize{0};
  uint32_t numBuffer{0};

  // minimal size for stride
  static constexpr uint64_t MIN_ALIGNMENT = 64;

  void set_size(uint64_t slotSize_);
  VkDeviceAddress get_addr(uint32_t idx) const;

  uint64_t size_device() const override { return stride * numBuffer; }

  bool on_device() const override { return buffer != VK_NULL_HANDLE; }

  template <typename T>
  T* map(uint32_t idx) const {
    return reinterpret_cast<T*>(static_cast<char*>(alloc_info.pMappedData) +
                                idx * stride);
  }

  void write(const uint32_t idx,
             const void* data,
             const uint64_t size,
             const uint64_t offset);
};

}  // namespace xev

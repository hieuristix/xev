#pragma once
#include <xev/resource/buffer.h>

namespace xev {

struct Arena : Resource {
  Arena(uint64_t size, VkBufferUsageFlags flags, VmaMemoryUsage usage)
      : buf(size, flags, usage), limit(size) {}

  Buffer buf;
  uint64_t ptr{0};    // current write cursor in bytes
  uint64_t limit{0};  // active upper bound in bytes (defaults to buf.size)

  uint64_t avail_bytes() const { return limit - ptr; }

  uint64_t size_device() const override { return buf.size_device(); }

  bool on_device() const override { return buf.on_device(); }

  VkDeviceAddress curr_addr() const { return buf.addr + ptr; }

  void align(uint64_t alignment);
  VkDeviceAddress reserve(uint64_t size, uint64_t alignment = 16);
  void reset_range(uint64_t offset, uint64_t size);
  void write(const void* data, uint64_t size);
  void set_ptr(uint64_t new_ptr);
  void clear();
};

}  // namespace xev

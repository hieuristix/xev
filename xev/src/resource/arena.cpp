#include <xev/logger.h>
#include <xev/resource/arena.h>

namespace xev {

void Arena::align(uint64_t alignment) {
  set_ptr((ptr + alignment - 1) & ~(alignment - 1));
}

VkDeviceAddress Arena::reserve(uint64_t size, uint64_t alignment) {
  align(alignment);
  VkDeviceAddress addr = curr_addr();
  set_ptr(ptr + size);
  return addr;
}

void Arena::reset_range(uint64_t offset, uint64_t size) {
  XEV_ASSERT(offset + size <= buf.size, "[arena] invalid range");
  ptr   = offset;
  limit = offset + size;
}

void Arena::write(const void* src, uint64_t size) {
  XEV_ASSERT(ptr + size <= limit,
             "[arena] not enough space in arena for writing");
  buf.write(src, size, ptr);
  ptr += size;
}

void Arena::set_ptr(uint64_t new_ptr) {
  XEV_ASSERT(new_ptr <= limit, "[arena] trying to set invalid ptr");
  ptr = new_ptr;
}

void Arena::clear() {
  ptr   = 0;
  limit = buf.size;
}

}  // namespace xev

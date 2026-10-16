#include <xev/resource/arena.h>
#include <xev/logger.h>

namespace xev {

void Arena::write(const void* src, uint64_t size) {
  XEV_ASSERT(ptr + size <= buf.size,
             "[arena] not enough space in arena for writing");
  buf.write(src, size, ptr);
  ptr += size;
}

void Arena::set_ptr(uint64_t new_ptr) {
  XEV_ASSERT(new_ptr <= buf.size, "[arena] trying to set invalid ptr");
  ptr = new_ptr;
}

void Arena::clear() {
  ptr = 0;
}

}  // namespace xev

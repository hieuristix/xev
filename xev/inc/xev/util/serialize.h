#pragma once
#include <zpp_bits.h>
#include <type_traits>

namespace glm {

template <typename Archive, typename T>
  requires std::is_trivially_copyable_v<T>
constexpr auto serialize(Archive& archive, T& v) {
  return archive(zpp::bits::as_bytes(v));
}

}  // namespace glm

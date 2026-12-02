#pragma once
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <zpp_bits.h>

namespace glm {

// zpp_bits cannot reflect glm types; serialize them component-wise.
template <typename Archive>
constexpr auto serialize(Archive& archive, vec2& v) {
  return archive(v.x, v.y);
}

template <typename Archive>
constexpr auto serialize(Archive& archive, vec3& v) {
  return archive(v.x, v.y, v.z);
}

template <typename Archive>
constexpr auto serialize(Archive& archive, vec4& v) {
  return archive(v.x, v.y, v.z, v.w);
}

template <typename Archive>
constexpr auto serialize(Archive& archive, uvec3& v) {
  return archive(v.x, v.y, v.z);
}

template <typename Archive>
constexpr auto serialize(Archive& archive, uvec4& v) {
  return archive(v.x, v.y, v.z, v.w);
}

template <typename Archive>
constexpr auto serialize(Archive& archive, quat& q) {
  return archive(q.x, q.y, q.z, q.w);
}

template <typename Archive>
constexpr auto serialize(Archive& archive, mat4& m) {
  return archive(m[0], m[1], m[2], m[3]);
}

}  // namespace glm

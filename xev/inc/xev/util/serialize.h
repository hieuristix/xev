#pragma once
#include <concepts>
#include <type_traits>

#include <zpp_bits.h>
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

namespace glm {

// zpp_bits cannot reflect glm types; serialize them component-wise (const +
// mutable)
template <typename Archive, typename T>
  requires std::same_as<std::remove_cvref_t<T>, vec2>
constexpr auto serialize(Archive& archive, T&& v) {
  return archive(v.x, v.y);
}

template <typename Archive, typename T>
  requires std::same_as<std::remove_cvref_t<T>, vec3>
constexpr auto serialize(Archive& archive, T&& v) {
  return archive(v.x, v.y, v.z);
}

template <typename Archive, typename T>
  requires std::same_as<std::remove_cvref_t<T>, vec4>
constexpr auto serialize(Archive& archive, T&& v) {
  return archive(v.x, v.y, v.z, v.w);
}

template <typename Archive, typename T>
  requires std::same_as<std::remove_cvref_t<T>, uvec3>
constexpr auto serialize(Archive& archive, T&& v) {
  return archive(v.x, v.y, v.z);
}

template <typename Archive, typename T>
  requires std::same_as<std::remove_cvref_t<T>, uvec4>
constexpr auto serialize(Archive& archive, T&& v) {
  return archive(v.x, v.y, v.z, v.w);
}

template <typename Archive, typename T>
  requires std::same_as<std::remove_cvref_t<T>, quat>
constexpr auto serialize(Archive& archive, T&& q) {
  return archive(q.x, q.y, q.z, q.w);
}

template <typename Archive, typename T>
  requires std::same_as<std::remove_cvref_t<T>, mat4>
constexpr auto serialize(Archive& archive, T&& m) {
  return archive(m[0], m[1], m[2], m[3]);
}

}  // namespace glm

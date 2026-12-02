#pragma once
#include <array>
#include <glm/glm.hpp>

namespace xev {

struct Camera;
struct Sphere;

struct Frustum {
  Frustum() = default;
  Frustum(const Camera& camera);
  ~Frustum();
  bool contains(const Sphere& sphere) const;

  constexpr static auto serialize(auto& archive, auto& self) {
    return archive(self.m_corners, self.m_planes);
  }

 private:
  // corner order in direction of +z, +y, +x (near to far, up to down, left to
  // right) For example: nul, nur, ndl, ndr, ...
  std::array<glm::vec3, 8> m_corners;
  std::array<glm::vec4, 6> m_planes;
};

}  // namespace xev

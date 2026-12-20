#pragma once
#include <cstdint>

#include <box3d/box3d.h>
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

namespace xev {

struct Physics {
  Physics(glm::vec3 gravity = {0.0f, 9.81f, 0.0f});
  ~Physics();

  Physics(const Physics&) = delete;
  Physics& operator=(const Physics&) = delete;

  void step(float dt);

  b3WorldId world() const { return m_worldId; }
  b3BodyId create_box(glm::vec3 pos,
                      glm::vec3 halfExtents,
                      b3BodyType type,
                      glm::quat rot = {1.0f, 0.0f, 0.0f, 0.0f},
                      float friction = 0.6f) const;
  b3BodyId create_capsule(glm::vec3 pos,
                          float radius,
                          float halfHeight,
                          b3BodyType type,
                          bool fixedRotation = true,
                          float friction = 0.0f) const;
  void destroy_body(b3BodyId id) const;

  glm::vec3 get_pos(b3BodyId id) const;
  glm::quat get_rot(b3BodyId id) const;
  b3RayResult raycast_closest(glm::vec3 origin,
                              glm::vec3 dir,
                              float maxDist) const;

  static constexpr float STEP_DT = 1.0f / 60.0f;
  static constexpr int SUBSTEP = 4;

 private:
  b3WorldId m_worldId{b3_nullWorldId};
  float m_accumulator{0.0f};
};

}  // namespace xev

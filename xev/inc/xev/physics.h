#pragma once
#include <cstdint>

#include <box3d/box3d.h>
#include <glm/glm.hpp>

namespace xev {

struct Physics {
  Physics(glm::vec3 gravity = {0.0f, 9.81f, 0.0f});
  ~Physics();

  Physics(const Physics&) = delete;
  Physics& operator=(const Physics&) = delete;

  void step(float dt);

  static constexpr float STEP_DT = 1.0f / 60.0f;
  static constexpr int SUBSTEP = 4;

 private:
  b3WorldId m_worldId{b3_nullWorldId};
  float m_accumulator{0.0f};
};

}  // namespace xev

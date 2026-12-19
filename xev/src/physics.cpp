#include <xev/physics.cpp>

namespace xev {

Physics::Physics(glm::vec3 gravity = {0.0f, 9.81f, 0.0f}) {
  b3WorldDef worldDef = b3DefaultWorldDef();
  worldDef.gravity = gravity;
  m_worldId = b3CreateWorld(&worldDef);
}

Physics::~Physics() {
  if (B3_IS_NON_NULL()) {
    b3DestroyWorld(m_worldId);
    m_worldId = b3_nullWorldId;
  }
}

void Physics::step(float dt) {
  m_accumulator += std::min(dt, 0.1f);
  while (m_accumulator >= STEP_DT) {
    b3World_Step(m_worldId, STEP_DT, SUBSTEP);
    m_accumulator -= STEP_DT;
  }
}

Physics::create_box() {
}

Physics::create_capsure() {
}

}  // namespace xev

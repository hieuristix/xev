#include <algorithm>
#include <xev/physics.h>

namespace xev {

Physics::Physics(glm::vec3 gravity) {
  b3WorldDef worldDef = b3DefaultWorldDef();
  worldDef.gravity = {gravity.x, gravity.y, gravity.z};
  m_worldId = b3CreateWorld(&worldDef);
}

Physics::~Physics() {
  if (B3_IS_NON_NULL(m_worldId)) {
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

}  // namespace xev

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

b3BodyId Physics::create_box(glm::vec3 pos,
                             glm::vec3 halfExtents,
                             b3BodyType type,
                             glm::quat rot,
                             float friction) const {
  b3BodyDef bodyDef = b3DefaultBodyDef();
  bodyDef.type = type;
  bodyDef.position = {pos.x, pos.y, pos.z};
  bodyDef.rotation = {{rot.x, rot.y, rot.z}, rot.w};
  b3BodyId body = b3CreateBody(m_worldId, &bodyDef);

  b3ShapeDef shapeDef = b3DefaultShapeDef();
  shapeDef.baseMaterial.friction = friction;
  b3BoxHull hull = b3MakeBoxHull(halfExtents.x, halfExtents.y, halfExtents.z);
  b3CreateHullShape(body, &shapeDef, &hull.base);
  return body;
}

b3BodyId Physics::create_capsule(glm::vec3 pos,
                                 float radius,
                                 float halfHeight,
                                 b3BodyType type,
                                 bool fixedRotation,
                                 float friction) const {
  b3BodyDef bodyDef = b3DefaultBodyDef();
  bodyDef.type = type;
  bodyDef.position = {pos.x, pos.y, pos.z};
  bodyDef.fixedRotation = fixedRotation;
  bodyDef.enableSleep = !fixedRotation;
  bodyDef.enableContactRecycling = false;
  b3BodyId body = b3CreateBody(m_worldId, &bodyDef);

  b3ShapeDef shapeDef = b3DefaultShapeDef();
  shapeDef.baseMaterial.friction = friction;
  b3Capsule capsule = {
      .center1 = {0.0f, -halfHeight, 0.0f},
      .center2 = {0.0f, halfHeight, 0.0f},
      .radius = radius,
  };
  b3CreateCapsuleShape(body, &shapeDef, &capsule);
  return body;
}

void Physics::destroy_body(b3BodyId id) const {
  if (B3_IS_NON_NULL(id)) b3DestroyBody(id);
}

glm::vec3 Physics::get_pos(b3BodyId id) const {
  b3Pos p = b3Body_GetPosition(id);
  return {static_cast<float>(p.x), static_cast<float>(p.y),
          static_cast<float>(p.z)};
}

glm::quat Physics::get_rot(b3BodyId id) const {
  b3Quat q = b3Body_GetRotation(id);
  return {q.s, q.v.x, q.v.y, q.v.z};
}

b3RayResult Physics::raycast_closest(glm::vec3 origin,
                                     glm::vec3 dir,
                                     float maxDist) const {
  glm::vec3 t = dir * maxDist;
  return b3World_CastRayClosest(m_worldId, {origin.x, origin.y, origin.z},
                                {t.x, t.y, t.z}, b3DefaultQueryFilter());
}

}  // namespace xev

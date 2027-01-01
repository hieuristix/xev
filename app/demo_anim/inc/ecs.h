#pragma once
#include <box3d/box3d.h>
#include <cstdint>
#include <entt/entt.hpp>
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include <xev/scene/entity.h>

namespace xev {
struct Scene;
struct Camera;
struct Physics;
}  // namespace xev

namespace ecs {

struct Input {
  const bool* keys = nullptr;
  float mouseRelX  = 0.0f;
  float mouseRelY  = 0.0f;
};

namespace com {

struct Movement {
  glm::vec3 velocity{0.0f};
  float speed     = 5.0f;
  float jumpSpeed = 6.0f;
  bool wantJump   = false;
};

struct OrbitCamera {
  float yaw         = 0.0f;
  float pitch       = -0.3f;
  float distance    = 6.0f;
  float sensitivity = 0.05f;
  glm::vec3 targetOffset{0.0f, -1.2f, 0.0f};
};

struct RigidBody {
  b3BodyId id = b3_nullBodyId;
  glm::vec3 visualOffset{0.0f};
  bool syncRotation = false;
};

enum struct AnimState : uint8_t {
  IDLE,
  RUNNING,
  DANCING,
};

struct AnimStateComp {
  AnimState state = AnimState::IDLE;
  xev::Entity animatorEntity{};
};

struct Player {};

}  // namespace com

namespace sys {

void init(xev::Scene& scene, xev::Physics& physics, xev::Entity& player);
void control(xev::Scene& scene, const Input& input);
void physics(xev::Scene& scene, xev::Physics& physics, float dt);
void camera(xev::Scene& scene, xev::Camera& activeCam);
void anim_state(xev::Scene& scene);

}  // namespace sys
}  // namespace ecs

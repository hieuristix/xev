#pragma once
#include <cstdint>
#include <box3d/box3d.h>
#include <entt/entt.hpp>
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <vector>

#include <xev/geometry/group.h>

namespace xev {
struct Scene;
struct Camera;
struct Physics;
struct Renderer3D;
}  // namespace xev

enum struct CharacterType : uint8_t;

namespace ecs {

struct Input {
  const bool* keys{nullptr};
  float mouseRelX{0.0f};
  float mouseRelY{0.0f};
};

namespace com {

struct Transform {
  glm::vec3 pos{0.0f};
  glm::quat rot{1.0f, 0.0f, 0.0f, 0.0f};
  glm::mat4 world_mat{1.0f};
};

struct Movement {
  glm::vec3 velocity{0.0f};
  float speed{5.0f};
  float jumpSpeed{6.0f};
  bool wantJump{false};
};

struct OrbitCamera {
  float yaw{0.0f};
  float pitch{-0.3f};
  float distance{6.0f};
  float sensitivity{0.05f};
  glm::vec3 targetOffset{0.0f, -1.2f, 0.0f};
};

struct RigidBody {
  b3BodyId id{b3_nullBodyId};
  glm::vec3 visualOffset{0.0f};
  bool syncRotation{false};
};

struct Mesh {
  entt::entity owner{entt::null};
  uint32_t meshIdx{0};
  glm::mat4 localOffset{1.0f};
};

enum struct AnimState : uint8_t {
  IDLE,
  RUNNING,
  DANCING,
};

struct Animation {
  AnimState state{AnimState::IDLE};
  float time{0.0f};
  uint32_t skelIdx{0};
  std::vector<xev::Sim3> samplePose;
  std::vector<glm::mat4> modelMats;
  std::vector<glm::mat4> skinningMats;
};

struct Player {};

}  // namespace com

namespace sys {

void init(entt::registry& registry,
          xev::Scene& scene,
          xev::Physics& physics,
          entt::entity& player,
          entt::entity& map);
void control(entt::registry& registry, const Input& input);
void physics(entt::registry& registry, xev::Physics& physics, float dt);
void camera(entt::registry& registry, xev::Camera& activeCam);
void transform(entt::registry& registry);
void animation(entt::registry& registry,
               const xev::Scene& scene,
               xev::Renderer3D& renderer3D,
               uint32_t frameIdx,
               float dt);
void render_sync(entt::registry& registry, xev::Scene& scene);

}  // namespace sys
}  // namespace ecs

#pragma once
#include <cstdint>
#include <entt/entt.hpp>
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <vector>

#include <xev/geometry/group.h>

namespace xev {
struct Scene;
struct Camera;
struct Renderer3D;
}  // namespace xev

enum struct CharacterType : uint8_t;

namespace ecs {
namespace com {

struct Transform {
  glm::vec3 pos{0.0f};
  glm::quat rot{1.0f, 0.0f, 0.0f, 0.0f};
  glm::mat4 world_mat{1.0f};
};

struct Movement {
  glm::vec3 velocity{0.0f};
  float speed{5.0f};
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
          entt::entity& player,
          entt::entity& map);
void movement(entt::registry& registry, float dt, const bool* keys);
void transform(entt::registry& registry);
void animation(entt::registry& registry,
               const xev::Scene& scene,
               xev::Renderer3D& renderer3D,
               uint32_t frameIdx,
               float dt);
void render_sync(entt::registry& registry, xev::Scene& scene);

}  // namespace sys
}  // namespace ecs

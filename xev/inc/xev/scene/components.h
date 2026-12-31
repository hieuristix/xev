#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include <entt/entt.hpp>
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include <xev/resource/light.h>

namespace xev {

constexpr uint32_t INVALID_INDEX = 0xFFFFFFFFu;

#ifdef XEV_DEV
enum struct WireframeMode : uint32_t {
  NONE    = 0,
  OVERLAY = 1,
  ONLY    = 2,
};
#endif

struct Environment {
  glm::vec3 ambientColor{1.0f};
  float ambientIntensity = 0.05f;
  glm::vec3 fogColor{0.0f};
  float fogDensity = 0.0f;
};

// stable entity identity across save/load, hierarchy links, and trigger targets
struct Id {
  uint64_t uuid = 0;
};

struct Name {
  std::string value;
};

struct Transform {
  glm::vec3 pos{0.0f};
  glm::quat rot{1.0f, 0.0f, 0.0f, 0.0f};
  glm::vec3 scale{1.0f};
  glm::mat4 world{1.0f};

  glm::mat4 local_mat() const {
    const glm::mat3 r = glm::mat3_cast(rot);
    return glm::mat4(glm::vec4(r[0] * scale.x, 0.0f),
                     glm::vec4(r[1] * scale.y, 0.0f),
                     glm::vec4(r[2] * scale.z, 0.0f), glm::vec4(pos, 1.0f));
  }
};

// intrusive linked tree for O(1) reparenting with zero per-entity heap allocs
struct Hierarchy {
  entt::entity parent      = entt::null;
  entt::entity firstChild  = entt::null;
  entt::entity prevSibling = entt::null;
  entt::entity nextSibling = entt::null;
};

struct MeshRef {
  uint32_t meshId       = INVALID_INDEX;
  uint32_t matId        = 0;
  entt::entity animator = entt::null;  // entity holding Animator if skinned
  bool visible          = true;
#ifdef XEV_DEV
  WireframeMode wireframe = WireframeMode::NONE;
#endif
};

struct Animator {
  uint32_t skelId   = INVALID_INDEX;
  uint32_t actionId = INVALID_INDEX;  // bind pose when unset
  float time        = 0.0f;
  bool playing      = true;
  bool looping      = true;

  // runtime skinning output (not serialized)
  std::vector<glm::mat4> skinningMats;
};

// position and direction are derived from the entity's Transform::world
struct Light {
  LightType type = LightType::POINT;
  glm::vec3 color{1.0f};
  float range     = 5.0f;
  float intensity = 1.0f;
  glm::vec2 offset{0.0f};
  uint32_t shadowmapId = 0;
};

struct CameraComp {
  float fovYDeg     = 70.0f;
  float nearPlane   = 0.01f;
  float farPlane    = 1000.0f;
  float aperture    = 2.8f;
  float shutterFreq = 125.0f;
  float iso         = 100.0f;
  bool primary      = false;
};

struct FuncPoint {};

struct Trigger {
  std::string eventName;
  uint64_t targetUuid = 0;
  bool once           = false;
  bool fired          = false;
};

}  // namespace xev

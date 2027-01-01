#include <SDL3/SDL.h>
#include <algorithm>
#include <cmath>
#include <glm/gtc/matrix_transform.hpp>
#include <string>

#include <xev/camera.h>
#include <xev/physics.h>
#include <xev/scene/scene.h>

#include "ecs.h"

namespace ecs::sys {

void init(xev::Scene& scene, xev::Physics& physics, xev::Entity& player) {
  player = scene.create("Player");
  player.add<com::Player>();
  player.add<com::Movement>();
  player.add<com::OrbitCamera>();

  b3BodyId playerBody =
      physics.create_capsule({0.0f, -0.9f, 0.0f}, 0.35f, 0.55f, b3_dynamicBody);
  player.add<com::RigidBody>(playerBody, glm::vec3(0.0f, 0.9f, 0.0f), false);

  xev::Entity map     = scene.create("Map");
  b3BodyId groundBody = physics.create_box({0.0f, 0.5f, 0.0f},
                                           {50.0f, 0.5f, 50.0f}, b3_staticBody);
  map.add<com::RigidBody>(groundBody, glm::vec3(0.0f), false);

  // find the imported animator entity and link it to player
  xev::Entity animEnt{};
  for (auto [e, _] : scene.view<xev::Animator>().each()) {
    animEnt = xev::Entity{e, &scene.registry};
    break;
  }
  player.add<com::AnimStateComp>(com::AnimState::IDLE, animEnt);

  // reparent imported mesh entities under player or map
  for (auto [e, nameComp, tf, mr] :
       scene.view<xev::Name, xev::Transform, xev::MeshRef>().each()) {
    const std::string& name = nameComp.value;
    bool isLegacyPlayer     = name.rfind("player", 0) == 0 ||
                          name.rfind("hieu", 0) == 0 ||
                          name.rfind("ngok", 0) == 0;
    if (isLegacyPlayer) {
      mr.visible = false;
      continue;
    }

    bool isMap = name.rfind("ground", 0) == 0 || name.rfind("Plane", 0) == 0 ||
                 name.rfind("map", 0) == 0 || name.rfind("Grid", 0) == 0;

    // preserve imported world transform when reparenting non-skinned meshes
    if (mr.animator == entt::null) {
      const glm::mat4 w = tf.world;
      tf.pos            = glm::vec3(w[3]);
      tf.scale = {glm::length(glm::vec3(w[0])), glm::length(glm::vec3(w[1])),
                  glm::length(glm::vec3(w[2]))};
      if (tf.scale.x > 1e-6f && tf.scale.y > 1e-6f && tf.scale.z > 1e-6f) {
        glm::mat3 r(glm::vec3(w[0]) / tf.scale.x, glm::vec3(w[1]) / tf.scale.y,
                    glm::vec3(w[2]) / tf.scale.z);
        tf.rot = glm::quat_cast(r);
      }
    }

    scene.set_parent(xev::Entity{e, &scene.registry}, isMap ? map : player);
  }
}

void control(xev::Scene& scene, const Input& input) {
  auto view =
      scene
          .view<com::Player, xev::Transform, com::Movement, com::OrbitCamera>();
  for (auto [entity, t, mov, cam] : view.each()) {
    cam.yaw += input.mouseRelX * cam.sensitivity;
    cam.pitch =
        std::clamp(cam.pitch + input.mouseRelY * cam.sensitivity, -0.8f, 0.5f);

    // rdf (+x right, +y down, +z forward)
    glm::vec3 camForward =
        glm::normalize(glm::vec3(std::sin(cam.yaw), 0.0f, std::cos(cam.yaw)));
    glm::vec3 camRight =
        glm::normalize(glm::vec3(camForward.z, 0.0f, -camForward.x));

    glm::vec3 moveDir{0.0f};
    if (input.keys[SDL_SCANCODE_W]) moveDir += camForward;
    if (input.keys[SDL_SCANCODE_S]) moveDir -= camForward;
    if (input.keys[SDL_SCANCODE_D]) moveDir += camRight;
    if (input.keys[SDL_SCANCODE_A]) moveDir -= camRight;

    if (glm::length(moveDir) > 0.001f) {
      moveDir      = glm::normalize(moveDir);
      mov.velocity = moveDir * mov.speed;
      float angle  = std::atan2(moveDir.x, -moveDir.z);
      t.rot        = glm::angleAxis(angle, glm::vec3(0.0f, -1.0f, 0.0f));
    } else {
      mov.velocity = glm::vec3(0.0f);
    }
    mov.wantJump = input.keys[SDL_SCANCODE_SPACE];
  }
}

void physics(xev::Scene& scene, xev::Physics& physics, float dt) {
  // push movement intent into box3d bodies
  auto moveView = scene.view<com::Movement, com::RigidBody>();
  for (auto [entity, mov, rb] : moveView.each()) {
    if (B3_IS_NULL(rb.id)) continue;
    b3Vec3 vel = b3Body_GetLinearVelocity(rb.id);
    vel.x      = mov.velocity.x;
    vel.z      = mov.velocity.z;
    if (mov.wantJump) {
      mov.wantJump = false;
      if (vel.y >= -0.1f) {
        glm::vec3 bodyPos = physics.get_pos(rb.id);
        b3RayResult hit =
            physics.raycast_closest(bodyPos, {0.0f, 1.0f, 0.0f}, 0.95f);
        if (hit.hit) vel.y = -mov.jumpSpeed;
      }
    }
    b3Body_SetLinearVelocity(rb.id, vel);
  }

  // step simulation
  physics.step(dt);

  // pull simulated poses back to transform
  auto syncView = scene.view<xev::Transform, com::RigidBody>();
  for (auto [entity, t, rb] : syncView.each()) {
    if (B3_IS_NULL(rb.id) || b3Body_GetType(rb.id) == b3_staticBody) continue;
    t.pos = physics.get_pos(rb.id) + rb.visualOffset;
    if (rb.syncRotation) t.rot = physics.get_rot(rb.id);
  }
}

void camera(xev::Scene& scene, xev::Camera& activeCam) {
  auto view = scene.view<com::Player, xev::Transform, com::OrbitCamera>();
  for (auto [entity, t, cam] : view.each()) {
    glm::vec3 target = t.pos + cam.targetOffset;
    glm::vec3 offset =
        glm::vec3(-std::sin(cam.yaw) * std::cos(cam.pitch), std::sin(cam.pitch),
                  -std::cos(cam.yaw) * std::cos(cam.pitch)) *
        cam.distance;

    activeCam.pos = target + offset;

    glm::vec3 f   = glm::normalize(target - activeCam.pos);
    glm::vec3 r   = glm::normalize(glm::cross(glm::vec3(0.0f, 1.0f, 0.0f), f));
    glm::vec3 d   = glm::cross(f, r);
    activeCam.rot = glm::quat_cast(glm::mat3(r, d, f));
  }
}

void anim_state(xev::Scene& scene) {
  for (auto [e, st, mov] :
       scene.view<com::AnimStateComp, com::Movement>().each()) {
    if (!st.animatorEntity.valid()) continue;
    auto& anim = st.animatorEntity.get<xev::Animator>();

    const bool isMoving = glm::length(mov.velocity) > 0.001f;
    if (isMoving && st.state != com::AnimState::RUNNING) {
      st.state      = com::AnimState::RUNNING;
      anim.actionId = (scene.actions.size() > 1) ? 1u : xev::INVALID_INDEX;
      anim.time     = 0.0f;
    } else if (!isMoving && st.state == com::AnimState::RUNNING) {
      st.state      = com::AnimState::IDLE;
      anim.actionId = xev::INVALID_INDEX;
      anim.time     = 0.0f;
    }
  }
}

}  // namespace ecs::sys

#include <SDL3/SDL.h>
#include <algorithm>
#include <cmath>
#include <glm/gtc/matrix_transform.hpp>
#include <string>

#include <xev/animation/math.h>
#include <xev/camera.h>
#include <xev/physics.h>
#include <xev/renderer3D.h>
#include <xev/resource/scene.h>

#include "character.h"
#include "ecs.h"

namespace ecs::sys {

void init(entt::registry& registry,
          xev::Scene& scene,
          xev::Physics& physics,
          entt::entity& player,
          entt::entity& map) {
  registry.clear();

  player = registry.create();
  registry.emplace<com::Player>(player);
  registry.emplace<com::Transform>(player);
  registry.emplace<com::Movement>(player);
  registry.emplace<com::OrbitCamera>(player);
  registry.emplace<com::Animation>(player);
  b3BodyId playerBody =
      physics.create_capsule({0.0f, -0.9f, 0.0f}, 0.35f, 0.55f, b3_dynamicBody);
  registry.emplace<com::RigidBody>(player, playerBody,
                                   glm::vec3(0.0f, 0.9f, 0.0f), false);

  map = registry.create();
  registry.emplace<com::Transform>(map);
  b3BodyId groundBody = physics.create_box(
      {0.0f, 0.5f, 0.0f}, {50.0f, 0.5f, 50.0f}, b3_staticBody);
  registry.emplace<com::RigidBody>(map, groundBody, glm::vec3(0.0f), false);

  // bind meshes to player or map
  for (uint32_t i = 0; i < scene.meshes.size(); ++i) {
    auto& mesh = scene.meshes[i];
    const std::string& name = mesh.get_name();

    // Hide any legacy player models (e.g. player.*, hieu.*, ngok.*)
    bool isLegacyPlayer = name.rfind("player", 0) == 0 ||
                          name.rfind("hieu", 0) == 0 ||
                          name.rfind("ngok", 0) == 0;
    if (isLegacyPlayer) {
      // mesh.set_model_mat(glm::mat4(0.0f));
      mesh.isVisible = false;
      continue;
    }

    bool isMap = name.rfind("ground", 0) == 0 || name.rfind("Plane", 0) == 0 ||
                 name.rfind("map", 0) == 0 || name.rfind("Grid", 0) == 0;

    auto e = registry.create();
    if (!isMap) {
      XEV_INFO(mesh.get_name());
      registry.emplace<com::Mesh>(e, player, i, mesh.get_model_mat());
    } else {
      registry.emplace<com::Mesh>(e, map, i, mesh.get_model_mat());
    }
  }
}

void control(entt::registry& registry, const Input& input) {
  auto view = registry.view<com::Player, com::Transform, com::Movement,
                            com::OrbitCamera>();
  for (auto [entity, t, mov, cam] : view.each()) {
    cam.yaw += input.mouseRelX * cam.sensitivity;
    cam.pitch =
        std::clamp(cam.pitch + input.mouseRelY * cam.sensitivity, -0.8f, 0.5f);

    // RDF (+X right, +Y down, +Z forward)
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
      moveDir = glm::normalize(moveDir);
      mov.velocity = moveDir * mov.speed;
      float angle = std::atan2(moveDir.x, -moveDir.z);
      t.rot = glm::angleAxis(angle, glm::vec3(0.0f, -1.0f, 0.0f));
    } else {
      mov.velocity = glm::vec3(0.0f);
    }
    mov.wantJump = input.keys[SDL_SCANCODE_SPACE];
  }
}

void physics(entt::registry& registry, xev::Physics& physics, float dt) {
  // push movement intent into Box3D bodies
  auto moveView = registry.view<com::Movement, com::RigidBody>();
  for (auto [entity, mov, rb] : moveView.each()) {
    if (B3_IS_NULL(rb.id)) continue;
    b3Vec3 vel = b3Body_GetLinearVelocity(rb.id);
    vel.x = mov.velocity.x;
    vel.z = mov.velocity.z;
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

  // pull simulated poses back to Transform
  auto syncView = registry.view<com::Transform, com::RigidBody>();
  for (auto [entity, t, rb] : syncView.each()) {
    if (B3_IS_NULL(rb.id) || b3Body_GetType(rb.id) == b3_staticBody) continue;
    t.pos = physics.get_pos(rb.id) + rb.visualOffset;
    if (rb.syncRotation) t.rot = physics.get_rot(rb.id);
  }
}

void camera(entt::registry& registry, xev::Camera& activeCam) {
  auto view = registry.view<com::Player, com::Transform, com::OrbitCamera>();
  for (auto [entity, t, cam] : view.each()) {
    glm::vec3 target = t.pos + cam.targetOffset;
    glm::vec3 offset =
        glm::vec3(-std::sin(cam.yaw) * std::cos(cam.pitch), std::sin(cam.pitch),
                  -std::cos(cam.yaw) * std::cos(cam.pitch)) *
        cam.distance;

    activeCam.pos = target + offset;

    glm::vec3 f = glm::normalize(target - activeCam.pos);
    glm::vec3 r = glm::normalize(glm::cross(glm::vec3(0.0f, 1.0f, 0.0f), f));
    glm::vec3 d = glm::cross(f, r);
    activeCam.rot = glm::quat_cast(glm::mat3(r, d, f));
  }
}

void transform(entt::registry& registry) {
  auto view = registry.view<com::Transform>();
  for (auto [entity, t] : view.each()) {
    t.world_mat =
        glm::translate(glm::mat4(1.0f), t.pos) * glm::mat4_cast(t.rot);
  }
}

void animation(entt::registry& registry,
               const xev::Scene& scene,
               xev::Renderer3D& renderer3D,
               uint32_t frameIdx,
               float dt) {
  if (scene.skeletons.empty()) return;

  auto view = registry.view<com::Animation, com::Movement>();
  for (auto [entity, anim, movement] : view.each()) {
    if (anim.skelIdx >= scene.skeletons.size()) continue;
    const auto& skel = scene.skeletons[anim.skelIdx];
    const size_t numBones = skel.parentIndices.size();
    if (numBones == 0) continue;

    const bool isMoving = glm::length(movement.velocity) > 0.001f;
    if (isMoving) {
      if (anim.state != com::AnimState::RUNNING) {
        anim.state = com::AnimState::RUNNING;
        anim.time = 0.0f;
      }
    } else if (anim.state == com::AnimState::RUNNING) {
      anim.state = com::AnimState::IDLE;
      anim.time = 0.0f;
    }

    anim.samplePose.resize(numBones);
    anim.modelMats.resize(numBones);
    anim.skinningMats.resize(numBones);

    if (anim.state == com::AnimState::RUNNING && scene.actions.size() > 1) {
      anim.time += dt;
      scene.actions[1].sample(anim.time, anim.samplePose);
    } else if (anim.state == com::AnimState::DANCING &&
               scene.actions.size() > 2) {
      anim.time += dt;
      scene.actions[2].sample(anim.time, anim.samplePose);
    } else {
      std::copy(skel.boneLocal.begin(), skel.boneLocal.end(),
                anim.samplePose.begin());
    }

    xev::forward_kinematics(anim.samplePose, skel.parentIndices,
                            skel.invBindMats, anim.modelMats, anim.skinningMats,
                            skel.rootTransform);
    renderer3D.upload_skinning(frameIdx, anim.skinningMats);
  }
}

void render_sync(entt::registry& registry, xev::Scene& scene) {
  auto view = registry.view<com::Mesh>();
  for (auto [entity, mesh_comp] : view.each()) {
    if (!registry.valid(mesh_comp.owner)) continue;
    if (mesh_comp.meshIdx >= scene.meshes.size()) continue;
    const auto& parent = registry.get<com::Transform>(mesh_comp.owner);
    scene.meshes[mesh_comp.meshIdx].set_model_mat(parent.world_mat *
                                                  mesh_comp.localOffset);
  }
}

}  // namespace ecs::sys

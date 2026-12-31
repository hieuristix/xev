#include <algorithm>
#include <cmath>
#include <vector>

#include <xev/animation/math.h>
#include <xev/scene/scene.h>
#include <xev/scene/systems.h>

namespace xev::sys {
namespace {

void update_subtree(entt::registry& registry,
                    entt::entity e,
                    const glm::mat4& parentWorld) {
  auto& tf = registry.get<Transform>(e);
  tf.world = parentWorld * tf.local_mat();

  entt::entity child = registry.get<Hierarchy>(e).firstChild;
  while (child != entt::null) {
    update_subtree(registry, child, tf.world);
    child = registry.get<Hierarchy>(child).nextSibling;
  }
}

}  // namespace

void update_transforms(Scene& scene) {
  for (auto [e, tf, h] : scene.view<Transform, Hierarchy>().each()) {
    if (h.parent != entt::null) continue;
    tf.world = tf.local_mat();

    entt::entity child = h.firstChild;
    while (child != entt::null) {
      update_subtree(scene.registry, child, tf.world);
      child = scene.registry.get<Hierarchy>(child).nextSibling;
    }
  }
}

void update_animations(Scene& scene, float dt) {
  if (scene.skeletons.empty()) return;

  // thread-local scratch buffers keep capacity warm across frames (zero allocs)
  thread_local std::vector<Sim3> samplePose;
  thread_local std::vector<glm::mat4> modelMats;

  for (auto [e, anim] : scene.view<Animator>().each()) {
    if (anim.skelId >= scene.skeletons.size()) continue;
    const Skeleton& skel  = scene.skeletons[anim.skelId];
    const size_t numBones = skel.parentIndices.size();
    if (numBones == 0) continue;

    samplePose.resize(numBones);
    modelMats.resize(numBones);
    anim.skinningMats.resize(numBones);

    if (anim.actionId < scene.actions.size()) {
      if (anim.playing) {
        anim.time += dt;
        const float dur = scene.actions[anim.actionId].duration;
        if (dur > 0.0f && anim.time > dur) {
          anim.time = anim.looping ? std::fmod(anim.time, dur) : dur;
        }
      }
      scene.actions[anim.actionId].sample(anim.time, samplePose);
    } else {
      std::copy(skel.boneLocal.begin(), skel.boneLocal.end(),
                samplePose.begin());
    }

    forward_kinematics(samplePose, skel.parentIndices, skel.invBindMats,
                       modelMats, anim.skinningMats, skel.rootTransform);
  }
}

}  // namespace xev::sys

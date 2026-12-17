#pragma once
#include <cstdint>
#include <span>

#include <glm/glm.hpp>

namespace xev {

struct Sim3;

inline constexpr uint16_t BONE_NO_PARENT = 0xFFFF;

void forward_kinematics(std::span<const Sim3> localTransform,
                        std::span<const uint16_t> parents,
                        std::span<const glm::mat4> invBindMat,
                        std::span<glm::mat4> modelTransform,
                        std::span<glm::mat4> skinning,
                        const glm::mat4& rootTransform = glm::mat4(1.0f));

}  // namespace xev

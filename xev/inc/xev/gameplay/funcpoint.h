#pragma once
#include <glm/glm.hpp>

namespace xev {

// functional points with functionality defined in application
// layer.
struct FuncPoint {
  FuncPoint() = default;
  FuncPoint(std::string name_, glm::vec3& position_)
      : name(std::move(name_)), position(position_) {}
  std::string name;
  glm::vec3 position;

  constexpr static auto serialize(auto& archive, auto& self) {
    return archive(self.name, self.position);
  }
};

}  // namespace xev

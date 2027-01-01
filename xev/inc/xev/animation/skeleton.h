#pragma once
#include <cstdint>
#include <vector>
#ifdef XEV_DEV
#include <string>
#endif

#include <glm/glm.hpp>

#include <xev/geometry/group.h>

namespace xev {

struct Skeleton {
  uint32_t id{0};
  glm::mat4 rootTransform{1.0f};
  std::vector<uint16_t> parentIndices;
  std::vector<glm::mat4> invBindMats;
  std::vector<Sim3> boneLocal;
#ifdef XEV_DEV
  std::vector<std::string> boneNames;
#endif

  // exclude dev-only boneNames so .xscene files stay compatible in dev and prod
  constexpr static auto serialize(auto& archive, auto& self) {
    return archive(self.id, self.rootTransform, self.parentIndices,
                   self.invBindMats, self.boneLocal);
  }
};

}  // namespace xev

#pragma once

namespace xev {

struct Scene;

namespace sys {

// propagates local transforms down the scene hierarchy into Transform::world
void update_transforms(Scene& scene);

// samples active actions and computes animator skinning matrices
void update_animations(Scene& scene, float dt);

}  // namespace sys
}  // namespace xev

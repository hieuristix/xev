#pragma once
#include <string_view>

#include <xev/scene/entity.h>

namespace xev {

struct FileSystem;
struct Scene;

namespace io {

// imports a .glb/.gltf file into scene and returns the spawned root entity
Entity load_gltf(const FileSystem& fs, std::string_view path, Scene& scene);

}  // namespace io
}  // namespace xev

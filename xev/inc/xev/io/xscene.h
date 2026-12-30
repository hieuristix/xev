#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>
#include <string_view>
#include <vector>

namespace xev {

struct FileSystem;
struct Scene;

namespace io {

constexpr std::array<char, 4> XSCENE_MAGIC = {'X', 'S', 'C', 'N'};
constexpr uint32_t XSCENE_VERSION          = 1;

// native binary scene format (.xscene): pools, env, camera, and entities
void save_xscene(const Scene& scene, const std::filesystem::path& outFile);
void load_xscene(const FileSystem& fs, std::string_view path, Scene& scene);

// in-memory entity snapshot for play-in-editor or level reset
std::vector<std::byte> serialize_entities(const Scene& scene);
void deserialize_entities(std::span<const std::byte> data, Scene& scene);

}  // namespace io
}  // namespace xev

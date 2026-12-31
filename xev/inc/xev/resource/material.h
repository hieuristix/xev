#pragma once
#include <xev/color.h>
#include <cstdint>
#include <string>

namespace xev {

// in-sync with shaders/material.slang
struct MaterialGPU {
  Color4<uint8_t> albedo;
  float metal_coef;
  float rough_coef;
  float emiss_coef;

  uint32_t albedo_texid;
  uint32_t metallic_roughness_texid;
};

struct Material {
  std::string name;

  Color4<uint8_t> albedo{};
  float metal_coef = 0.0f;
  float rough_coef = 0.0f;
  float emiss_coef = 0.0f;

  // indices into Scene::images (0xFFFFFFFF = none)
  uint32_t albedo_texid{0xFFFFFFFF};
  uint32_t metallic_roughness_texid{0xFFFFFFFF};

  constexpr static auto serialize(auto& archive, auto& self) {
    return archive(self.name, self.albedo, self.metal_coef, self.rough_coef,
                   self.emiss_coef, self.albedo_texid,
                   self.metallic_roughness_texid);
  }
};

}  // namespace xev

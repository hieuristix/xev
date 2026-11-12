#pragma once
#define GLM_FORCE_DEPTH_ZERO_TO_ONE
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>

#include <xev/geometry/frustum.h>

namespace xev {

struct Mesh;

enum CAMERA_TYPE {
  CAM_PERSPECTIVE,
  CAM_OTHOGRAPHIC,
};

struct Camera {
  Camera();
  Camera(glm::quat rot_, glm::vec3 pos_, float fov_deg);
  Camera(glm::quat rot_, glm::vec3 pos_, float fovx_deg, float fovy_deg);
  Camera(glm::quat rot_,
         glm::vec3 pos_,
         float fovx_deg,
         float fovy_deg,
         float shift_x_,
         float shift_y_);

  glm::mat4 create_view_mat() const;
  glm::mat4 create_proj_mat() const;
  glm::mat4 create_vp_mat() const;
  void compute_frustum();

  void set_aspect(float aspect);
  void set_fov_deg(float deg);

  float ev100() const;
  float exposure() const;

  bool can_see(const Mesh& mesh) const;

  glm::quat rot;
  glm::vec3 pos;
  Frustum frustum;

  float aperture = 2.8f;
  float shutter_freq = 125.0f;
  float iso = 100.0f;

  float aspect = 1.0f;
  float fovx_rad = glm::radians(70.);
  float fovy_rad = glm::radians(70.);
  float shift_x = 0.0;
  float shift_y = 0.0;
  float near = 0.01f;
  float far = 1000.0;

  constexpr static auto serialize(auto& archive, auto& self) {
    return archive(self.rot, self.pos, self.frustum, self.aperture,
                   self.shutter_freq, self.iso, self.aspect, self.fovx_rad,
                   self.fovy_rad, self.shift_x, self.shift_y, self.near,
                   self.far);
  }
};

}  // namespace xev

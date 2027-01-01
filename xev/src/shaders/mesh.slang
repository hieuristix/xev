#language slang 2026
// #define DEBUG_MESH_NORMAL
// #define DEBUG_MESH_DEPTH
// #define DEBUG_MESH_ALBEDO

module mesh;
__include light;
__include scene;
__include material;
__include postprocess;

import global_desc;
import pbr;

struct VertexIn {
  float3 position;
  float3 normal;
  float2 uv;
};

struct InstanceData {
  column_major float4x4 model_mat;
  uint32_t mat_id;
#ifdef XEV_DEV
  uint32_t wireframe_mode;
  uint32_t pad0;
  uint32_t pad1;
#else
  uint32_t pad0;
  uint32_t pad1;
  uint32_t pad2;
#endif
};

struct VertexOut {
  float4 position : SV_POSITION;
  float3 normal;
  float2 uv;
  uint32_t face_id : PRIMITIVE_ID;
  float3 pix_xyz;
  nointerpolation uint32_t mat_id;
#ifdef XEV_DEV
  float3 bary;
  nointerpolation uint32_t wireframe_mode;
#endif
};

struct PushConstants {
  column_major float4x4 view_proj;
  float3 cam_xyz;
  uint32_t padding;
  Scene* scene_ptr;
  VertexIn* vert_ptr;
  InstanceData* instances;
#ifdef XEV_DEV
  uint32_t* index_ptr;
#endif
};

[[vk::push_constant]]
uniform PushConstants pc;

#ifdef XEV_DEV
static const float3 baryCoords[3] = {
    float3(1.0, 0.0, 0.0),
    float3(0.0, 1.0, 0.0),
    float3(0.0, 0.0, 1.0),
};
#endif

[shader("vertex")]
VertexOut main(uint32_t vid : SV_VertexID, uint32_t iid : SV_InstanceID) {
  VertexOut vo;
#ifdef XEV_DEV
  uint32_t idx = pc.index_ptr[vid];
  VertexIn vi = pc.vert_ptr[idx];
#else
  VertexIn vi = pc.vert_ptr[vid];
#endif
  InstanceData inst = pc.instances[iid];
  float4 world_pos = mul(inst.model_mat, float4(vi.position, 1.0));
  vo.position = mul(pc.view_proj, world_pos);
  vo.normal = normalize(mul((float3x3)inst.model_mat, vi.normal));
  vo.uv = vi.uv;
  vo.face_id = vid / 3;
  vo.pix_xyz = world_pos.xyz;
  vo.mat_id = inst.mat_id;
#ifdef XEV_DEV
  vo.bary = baryCoords[vid % 3];
  vo.wireframe_mode = inst.wireframe_mode;
#endif
  return vo;
}

[shader("fragment")]
float4 main(VertexOut vo): SV_TARGET {
#ifdef DEBUG_MESH_DEPTH
  float r = vo.normal.z * 0.5 + 0.5;
  float g = vo.normal.z * 0.5 + 0.5;
  float b = vo.normal.z * 0.5 + 0.5;
  return float4(r, g, b, 1.0);
#elif defined(DEBUG_MESH_NORMAL)
  float r = vo.normal.x * 0.5 + 0.5;
  float g = vo.normal.y * 0.5 + 0.5;
  float b = vo.normal.z * 0.5 + 0.5;
  return float4(r, g, b, 1.0);
#elif defined(DEBUG_MESH_ALBEDO)
  Material mat = pc.scene_ptr->materials[vo.mat_id];
  float3 diffuse = sample2DLinear(mat.albedo_texid, vo.uv).rgb;
  return float4(diffuse, 1.0);
#else
#ifdef XEV_DEV
  float edgeFactor = 1.0;
  if (vo.wireframe_mode != 0) {
    float3 d = fwidth(vo.bary);
    float3 f = smoothstep(float3(0.0), d * 1.5, vo.bary);
    edgeFactor = min(min(f.x, f.y), f.z);
    if (vo.wireframe_mode == 2) {
      if (edgeFactor > 0.5) discard;
      return float4(0.0, 1.0, 0.4, 1.0);
    }
  }
#endif

  Material mat = pc.scene_ptr->materials[vo.mat_id];
  float3 base_color = float3(mat.albedo.xyz) / 255.0f;
  float3 diffuse = base_color * sample2DLinear(mat.albedo_texid, vo.uv).rgb;
  float4 metallic_roughness = sample2DLinear(mat.metallic_roughness_texid, vo.uv);
  float roughness = metallic_roughness.g * mat.rough_coef;
  float metallic = metallic_roughness.b * mat.metal_coef;
  float ao = (mat.metallic_roughness_texid != 0xFFFFFFFF) ? metallic_roughness.r : 1.0;

  float3 f0 = lerp(float3(0.04), diffuse, metallic);
  float3 cam_xyz = pc.cam_xyz;
  float3 pix_xyz = vo.pix_xyz;

  float3 v = normalize(cam_xyz - pix_xyz);
  float3 n = vo.normal;
  float3 color = float3(0.0);

  // ambiance
  color += diffuse
    * (pc.scene_ptr->ambient_color * pc.scene_ptr->ambient_intensity)
    * ao;

  for (int i = 0; i < pc->scene_ptr->num_lights; i++) {
    Light light = pc->scene_ptr->lights[i];
    float3 l = normalize(light.xyz - pix_xyz); // for light
    float3 h = normalize(v + l);
    float dist = length(light.xyz - pix_xyz);
    float3 radiance = light.color * light.intensity / (dist * dist);
    color += brdf(diffuse, roughness, metallic, f0, v, n, l, h) *
             radiance;
  }

  color *= pc.scene_ptr->exposure;
  color = ACESFilm(color);
  color = pow(color, float3(1.0 / 2.2));

#ifdef XEV_DEV
  if (vo.wireframe_mode == 1) {
    color = lerp(float3(0.0, 1.0, 0.4), color, edgeFactor);
  }
#endif
  return float4(color, 1.0);
#endif
}

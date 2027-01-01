#include <algorithm>
#include <cmath>
#include <filesystem>

#include <tiny_gltf.h>
#include <glm/gtc/type_ptr.hpp>

#include <xev/animation/interp.h>
#include <xev/animation/math.h>
#include <xev/filesystem/fs.h>
#include <xev/io/gltf.h>
#include <xev/logger.h>
#include <xev/scene/scene.h>
#include <xev/scene/systems.h>
#include <xev/util/string_hash.h>

namespace xev::io {
namespace {

struct PrimRef {
  uint32_t meshId = INVALID_INDEX;
  uint32_t matId  = 0;
};

void parse_mesh_primitives(std::vector<Mesh>& outMeshes,
                           std::vector<PrimRef>& outPrims,
                           const tinygltf::Model& model,
                           const tinygltf::Mesh& gltfMesh,
                           uint32_t matBase) {
  for (const tinygltf::Primitive& pri : gltfMesh.primitives) {
    if (pri.mode != -1 && pri.mode != TINYGLTF_MODE_TRIANGLES) continue;
    auto pos_it = pri.attributes.find("POSITION");
    if (pos_it == pri.attributes.end()) continue;

    const auto& posAcc  = model.accessors[pos_it->second];
    const size_t vCount = posAcc.count;

    std::vector<Mesh::Vertex> vertices(vCount);
    std::vector<glm::uvec3> faces;
    std::vector<glm::uvec4> boneIndices;
    std::vector<glm::vec4> boneWeights;

    const uint32_t matId = (pri.material >= 0)
                               ? (matBase + static_cast<uint32_t>(pri.material))
                               : 0;

    // positions (gltf rub -> xev rdf: negate y and z)
    {
      const auto& bv   = model.bufferViews[posAcc.bufferView];
      const int stride = posAcc.ByteStride(bv);
      const auto* data = model.buffers[bv.buffer].data.data() + bv.byteOffset +
                         posAcc.byteOffset;

      for (size_t i = 0; i < vCount; ++i) {
        const float* v = reinterpret_cast<const float*>(data + i * stride);
        vertices[i].position = {v[0], -v[1], -v[2]};
      }
    }

    // normals
    {
      auto it = pri.attributes.find("NORMAL");
      if (it != pri.attributes.end()) {
        const auto& acc  = model.accessors[it->second];
        const auto& bv   = model.bufferViews[acc.bufferView];
        const int stride = acc.ByteStride(bv);
        const auto* data = model.buffers[bv.buffer].data.data() +
                           bv.byteOffset + acc.byteOffset;

        for (size_t i = 0; i < acc.count; ++i) {
          const float* n = reinterpret_cast<const float*>(data + i * stride);
          vertices[i].normal = {n[0], -n[1], -n[2]};
        }
      }
    }

    // uvs
    {
      auto it = pri.attributes.find("TEXCOORD_0");
      if (it != pri.attributes.end()) {
        const auto& acc  = model.accessors[it->second];
        const auto& bv   = model.bufferViews[acc.bufferView];
        const int stride = acc.ByteStride(bv);
        const auto* data = model.buffers[bv.buffer].data.data() +
                           bv.byteOffset + acc.byteOffset;

        for (size_t i = 0; i < acc.count; ++i) {
          const float* u = reinterpret_cast<const float*>(data + i * stride);
          vertices[i].uv = {u[0], u[1]};
        }
      }
    }

    // faces (write directly without intermediate index buffer allocation)
    {
      if (pri.indices >= 0) {
        const auto& acc  = model.accessors[pri.indices];
        const auto& bv   = model.bufferViews[acc.bufferView];
        const auto* data = model.buffers[bv.buffer].data.data() +
                           bv.byteOffset + acc.byteOffset;

        faces.reserve(acc.count / 3);
        if (acc.componentType == TINYGLTF_COMPONENT_TYPE_UNSIGNED_BYTE) {
          for (size_t i = 0; i + 2 < acc.count; i += 3) {
            faces.emplace_back(data[i], data[i + 2], data[i + 1]);
          }
        } else if (acc.componentType ==
                   TINYGLTF_COMPONENT_TYPE_UNSIGNED_SHORT) {
          const auto* p = reinterpret_cast<const uint16_t*>(data);
          for (size_t i = 0; i + 2 < acc.count; i += 3) {
            faces.emplace_back(p[i], p[i + 2], p[i + 1]);
          }
        } else if (acc.componentType == TINYGLTF_COMPONENT_TYPE_UNSIGNED_INT) {
          const auto* p = reinterpret_cast<const uint32_t*>(data);
          for (size_t i = 0; i + 2 < acc.count; i += 3) {
            faces.emplace_back(p[i], p[i + 2], p[i + 1]);
          }
        } else {
          continue;
        }
      } else {
        faces.reserve(vCount / 3);
        for (uint32_t i = 0; i + 2 < vCount; i += 3) {
          faces.emplace_back(i, i + 2, i + 1);
        }
      }
    }

    // skinning palette
    {
      auto bIt = pri.attributes.find("JOINTS_0");
      auto wIt = pri.attributes.find("WEIGHTS_0");
      if (bIt != pri.attributes.end() && wIt != pri.attributes.end()) {
        const auto& bAcc  = model.accessors[bIt->second];
        const auto& bBv   = model.bufferViews[bAcc.bufferView];
        const auto* bData = model.buffers[bBv.buffer].data.data() +
                            bBv.byteOffset + bAcc.byteOffset;
        const int bStride = bAcc.ByteStride(bBv);

        const auto& wAcc  = model.accessors[wIt->second];
        const auto& wBv   = model.bufferViews[wAcc.bufferView];
        const auto* wData = model.buffers[wBv.buffer].data.data() +
                            wBv.byteOffset + wAcc.byteOffset;
        const int wStride = wAcc.ByteStride(wBv);

        boneIndices.resize(vCount);
        boneWeights.resize(vCount);

        for (size_t i = 0; i < vCount; ++i) {
          const auto* bp = bData + i * bStride;
          if (bAcc.componentType == TINYGLTF_COMPONENT_TYPE_UNSIGNED_BYTE) {
            boneIndices[i] = {bp[0], bp[1], bp[2], bp[3]};
          } else if (bAcc.componentType ==
                     TINYGLTF_COMPONENT_TYPE_UNSIGNED_SHORT) {
            const auto* s  = reinterpret_cast<const uint16_t*>(bp);
            boneIndices[i] = {s[0], s[1], s[2], s[3]};
          }

          const auto* wp = wData + i * wStride;
          if (wAcc.componentType == TINYGLTF_COMPONENT_TYPE_FLOAT) {
            boneWeights[i] = *reinterpret_cast<const glm::vec4*>(wp);
          } else if (wAcc.componentType ==
                     TINYGLTF_COMPONENT_TYPE_UNSIGNED_BYTE) {
            boneWeights[i] = glm::vec4(wp[0], wp[1], wp[2], wp[3]) / 255.0f;
          } else if (wAcc.componentType ==
                     TINYGLTF_COMPONENT_TYPE_UNSIGNED_SHORT) {
            const auto* s  = reinterpret_cast<const uint16_t*>(wp);
            boneWeights[i] = glm::vec4(s[0], s[1], s[2], s[3]) / 65535.0f;
          }

          float sum = boneWeights[i].x + boneWeights[i].y + boneWeights[i].z +
                      boneWeights[i].w;
          if (sum > 1e-6f) boneWeights[i] /= sum;
        }
      }
    }

    uint32_t meshId = static_cast<uint32_t>(outMeshes.size());
    outMeshes.emplace_back(std::move(vertices), std::move(faces),
                           std::move(boneIndices), std::move(boneWeights));
    outPrims.push_back(PrimRef{meshId, matId});
  }
}

void parse_animations(const tinygltf::Model& model, Scene& scene) {
  const size_t numNodes = model.nodes.size();
  std::vector<int> parentLookup(numNodes, -1);
  for (size_t p = 0; p < numNodes; ++p) {
    for (int c : model.nodes[p].children) {
      parentLookup[c] = static_cast<int>(p);
    }
  }

  auto acc_to_ptr = [&](int accIdx) {
    const auto& acc = model.accessors[accIdx];
    const auto& bv  = model.bufferViews[acc.bufferView];
    return model.buffers[bv.buffer].data.data() + bv.byteOffset +
           acc.byteOffset;
  };

  auto node_local_xev = [&](int nodeIdx) -> glm::mat4 {
    const auto& n = model.nodes[nodeIdx];
    if (n.matrix.size() == 16) {
      const glm::mat4 gltf2xev =
          glm::scale(glm::mat4(1.0f), glm::vec3(1.0f, -1.0f, -1.0f));
      return gltf2xev * glm::mat4(glm::make_mat4(n.matrix.data())) * gltf2xev;
    }

    Sim3 tr{};
    if (n.translation.size() == 3)
      tr.p = {static_cast<float>(n.translation[0]),
              static_cast<float>(-n.translation[1]),
              static_cast<float>(-n.translation[2])};
    if (n.rotation.size() == 4)
      tr.r = glm::quat(static_cast<float>(n.rotation[3]),
                       static_cast<float>(n.rotation[0]),
                       static_cast<float>(-n.rotation[1]),
                       static_cast<float>(-n.rotation[2]));
    if (n.scale.size() == 3)
      tr.s = {static_cast<float>(n.scale[0]), static_cast<float>(n.scale[1]),
              static_cast<float>(n.scale[2])};
    return tr.as_mat();
  };

  std::vector<uint16_t> jointNode2bone(numNodes, BONE_NO_PARENT);

  for (size_t s = 0; s < model.skins.size(); ++s) {
    const auto& gltfSkin   = model.skins[s];
    const uint32_t numBone = static_cast<uint32_t>(gltfSkin.joints.size());

    std::fill(jointNode2bone.begin(), jointNode2bone.end(), BONE_NO_PARENT);
    for (uint16_t b = 0; b < numBone; ++b)
      jointNode2bone[gltfSkin.joints[b]] = b;

    Skeleton skel;
    skel.id = gltfSkin.name.empty() ? static_cast<uint32_t>(s)
                                    : string2hash(gltfSkin.name);
    skel.parentIndices.resize(numBone);
    skel.boneLocal.resize(numBone);
    skel.invBindMats.resize(numBone, glm::mat4(1.0f));
#ifdef XEV_DEV
    skel.boneNames.resize(numBone);
#endif

    for (uint16_t b = 0; b < numBone; ++b) {
      const int boneNodeIdx = gltfSkin.joints[b];
      const auto& bn        = model.nodes[boneNodeIdx];
      const int pIdx        = parentLookup[boneNodeIdx];
      skel.parentIndices[b] =
          (pIdx < 0) ? BONE_NO_PARENT : jointNode2bone[pIdx];
#ifdef XEV_DEV
      skel.boneNames[b] = bn.name;
#endif

      Sim3& bind = skel.boneLocal[b];
      if (bn.translation.size() == 3)
        bind.p = {static_cast<float>(bn.translation[0]),
                  static_cast<float>(-bn.translation[1]),
                  static_cast<float>(-bn.translation[2])};
      if (bn.rotation.size() == 4)
        bind.r = glm::quat(static_cast<float>(bn.rotation[3]),
                           static_cast<float>(bn.rotation[0]),
                           static_cast<float>(-bn.rotation[1]),
                           static_cast<float>(-bn.rotation[2]));
      if (bn.scale.size() == 3)
        bind.s = {static_cast<float>(bn.scale[0]),
                  static_cast<float>(bn.scale[1]),
                  static_cast<float>(bn.scale[2])};
    }

    // accumulate non-bone ancestor transforms (e.g. mixamo 0.01 armature scale)
    if (numBone > 0) {
      glm::mat4 ancestorMat(1.0f);
      int curr = parentLookup[gltfSkin.joints[0]];
      while (curr >= 0 && jointNode2bone[curr] == BONE_NO_PARENT) {
        ancestorMat = node_local_xev(curr) * ancestorMat;
        curr        = parentLookup[curr];
      }
      skel.rootTransform = ancestorMat;
    }

    if (gltfSkin.inverseBindMatrices >= 0) {
      const auto* ibm = reinterpret_cast<const glm::mat4*>(
          acc_to_ptr(gltfSkin.inverseBindMatrices));
      const glm::mat4 gltf2xev =
          glm::scale(glm::mat4(1.0f), glm::vec3(1.0f, -1.0f, -1.0f));
      for (uint32_t b = 0; b < numBone; ++b)
        skel.invBindMats[b] = gltf2xev * ibm[b] * gltf2xev;
    }

    // bake animations targeting this skin
    for (size_t i = 0; i < model.animations.size(); ++i) {
      const auto& gltfAnim = model.animations[i];
      float duration       = 0.0f;
      bool targetsSkin     = false;

      for (const auto& ch : gltfAnim.channels) {
        if (ch.target_node < 0 ||
            static_cast<size_t>(ch.target_node) >= numNodes)
          continue;
        if (jointNode2bone[ch.target_node] == BONE_NO_PARENT) continue;
        targetsSkin = true;

        const auto& inAcc =
            model.accessors[gltfAnim.samplers[ch.sampler].input];
        if (inAcc.count > 0) {
          const auto* times = reinterpret_cast<const float*>(
              acc_to_ptr(gltfAnim.samplers[ch.sampler].input));
          duration = std::max(duration, times[inAcc.count - 1]);
        }
      }
      if (!targetsSkin) continue;

      Action act;
      act.id        = gltfAnim.name.empty() ? static_cast<uint32_t>(i)
                                            : string2hash(gltfAnim.name);
      act.fps       = 30.0f;
      act.duration  = duration;
      act.numBones  = numBone;
      act.numFrames = std::max(
          1u, static_cast<uint32_t>(std::round(duration * act.fps)) + 1);
      act.track.resize(static_cast<size_t>(act.numFrames) * numBone);

      for (uint32_t f = 0; f < act.numFrames; ++f) {
        std::copy(skel.boneLocal.begin(), skel.boneLocal.end(),
                  act.track.begin() + static_cast<size_t>(f) * numBone);
      }

      for (const auto& ch : gltfAnim.channels) {
        if (ch.target_node < 0 ||
            static_cast<size_t>(ch.target_node) >= numNodes)
          continue;
        uint16_t b = jointNode2bone[ch.target_node];
        if (b == BONE_NO_PARENT) continue;

        const auto& samp  = gltfAnim.samplers[ch.sampler];
        const auto& inAcc = model.accessors[samp.input];
        if (inAcc.count == 0) continue;

        const auto* times =
            reinterpret_cast<const float*>(acc_to_ptr(samp.input));
        const auto* vals =
            reinterpret_cast<const float*>(acc_to_ptr(samp.output));
        const bool isCubic  = (samp.interpolation == "CUBICSPLINE");
        const bool isStep   = (samp.interpolation == "STEP");
        const size_t comps  = (ch.target_path == "rotation") ? 4 : 3;
        const size_t stride = isCubic ? comps * 3 : comps;
        const size_t valOff = isCubic ? comps : 0;

        for (uint32_t f = 0; f < act.numFrames; ++f) {
          float t     = static_cast<float>(f) / act.fps;
          size_t k0   = 0;
          size_t k1   = 0;
          float alpha = 0.0f;

          if (t <= times[0]) {
            k0 = k1 = 0;
          } else if (t >= times[inAcc.count - 1]) {
            k0 = k1 = inAcc.count - 1;
          } else {
            const float* it = std::upper_bound(times, times + inAcc.count, t);

            k1       = static_cast<size_t>(it - times);
            k0       = k1 - 1;
            float dt = times[k1] - times[k0];
            alpha    = (!isStep && dt > 1e-6f) ? (t - times[k0]) / dt : 0.0f;
          }

          const float* v0 = vals + k0 * stride + valOff;
          const float* v1 = vals + k1 * stride + valOff;
          Sim3& dst       = act.track[static_cast<size_t>(f) * numBone + b];

          if (ch.target_path == "translation") {
            dst.p = glm::mix(glm::vec3(v0[0], -v0[1], -v0[2]),
                             glm::vec3(v1[0], -v1[1], -v1[2]), alpha);
          } else if (ch.target_path == "rotation") {
            dst.r = nlerp(glm::quat(v0[3], v0[0], -v0[1], -v0[2]),
                          glm::quat(v1[3], v1[0], -v1[1], -v1[2]), alpha);
          } else if (ch.target_path == "scale") {
            dst.s = glm::mix(glm::vec3(v0[0], v0[1], v0[2]),
                             glm::vec3(v1[0], v1[1], v1[2]), alpha);
          }
        }
      }

      XEV_INFO("Parsed action '{}' ({} frames, {:.2f}s)", gltfAnim.name,
               act.numFrames, act.duration);
      scene.actions.push_back(std::move(act));
    }

    scene.skeletons.push_back(std::move(skel));
  }
}

void extract_node_trs(const tinygltf::Node& node, Transform& tf) {
  if (node.matrix.size() == 16) {
    const glm::mat4 gltf2xev =
        glm::scale(glm::mat4(1.0f), glm::vec3(1.0f, -1.0f, -1.0f));
    glm::mat4 m =
        gltf2xev * glm::mat4(glm::make_mat4(node.matrix.data())) * gltf2xev;

    tf.pos   = glm::vec3(m[3]);
    tf.scale = {glm::length(glm::vec3(m[0])), glm::length(glm::vec3(m[1])),
                glm::length(glm::vec3(m[2]))};
    glm::mat3 rMat(glm::vec3(m[0]) / tf.scale.x, glm::vec3(m[1]) / tf.scale.y,
                   glm::vec3(m[2]) / tf.scale.z);
    tf.rot = glm::quat_cast(rMat);
    return;
  }

  if (node.translation.size() == 3)
    tf.pos = {static_cast<float>(node.translation[0]),
              static_cast<float>(-node.translation[1]),
              static_cast<float>(-node.translation[2])};
  if (node.rotation.size() == 4)
    tf.rot = glm::quat(static_cast<float>(node.rotation[3]),
                       static_cast<float>(node.rotation[0]),
                       static_cast<float>(-node.rotation[1]),
                       static_cast<float>(-node.rotation[2]));
  if (node.scale.size() == 3)
    tf.scale = {static_cast<float>(node.scale[0]),
                static_cast<float>(node.scale[1]),
                static_cast<float>(node.scale[2])};
}

}  // namespace

Entity load_gltf(const FileSystem& fs, std::string_view path, Scene& scene) {
  tinygltf::Model model;
  tinygltf::TinyGLTF loader;
  std::string err;
  std::string warn;

  std::vector<uint8_t> data = fs.read(path);
  fs.attach(loader);

  bool ok =
      (path.size() >= 4 && path.substr(path.size() - 4) == ".glb")
          ? loader.LoadBinaryFromMemory(&model, &err, &warn, data.data(),
                                        static_cast<unsigned int>(data.size()),
                                        "")
          : loader.LoadASCIIFromString(
                &model, &err, &warn, reinterpret_cast<const char*>(data.data()),
                static_cast<unsigned int>(data.size()), "");

  if (!warn.empty()) XEV_WARN("glTF Warning: {}", warn);
  if (!err.empty()) XEV_ERROR("glTF Error: {}", err);
  if (!ok) return {};

  const uint32_t imgBase  = static_cast<uint32_t>(scene.images.size());
  const uint32_t matBase  = static_cast<uint32_t>(scene.materials.size());
  const uint32_t skelBase = static_cast<uint32_t>(scene.skeletons.size());

  // parse images (move 4-channel buffers instead of copying raw pixels)
  for (auto& gi : model.images) {
    Image img{static_cast<uint32_t>(gi.width), static_cast<uint32_t>(gi.height),
              VK_FORMAT_R8G8B8A8_SRGB,
              VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT};

    if (gi.component == 3) {
      img.host_data.resize(gi.width * gi.height * 4);
      for (size_t i = 0; i < static_cast<size_t>(gi.width * gi.height); ++i) {
        img.host_data[i * 4 + 0] = gi.image[i * 3 + 0];
        img.host_data[i * 4 + 1] = gi.image[i * 3 + 1];
        img.host_data[i * 4 + 2] = gi.image[i * 3 + 2];
        img.host_data[i * 4 + 3] = 255;
      }
    } else if (gi.component == 4) {
      img.host_data = std::move(gi.image);
    }

    scene.images.push_back(std::move(img));
    scene.imageTexIds.push_back(INVALID_INDEX);
  }

  // parse materials (texture ids index into scene.images)
  for (const auto& gm : model.materials) {
    Material mat;
    mat.name       = gm.name;
    mat.albedo     = Color4<uint8_t>(gm.pbrMetallicRoughness.baseColorFactor);
    mat.metal_coef = static_cast<float>(gm.pbrMetallicRoughness.metallicFactor);
    mat.rough_coef =
        static_cast<float>(gm.pbrMetallicRoughness.roughnessFactor);

    int albIdx       = gm.pbrMetallicRoughness.baseColorTexture.index;
    mat.albedo_texid = (albIdx >= 0) ? (imgBase + model.textures[albIdx].source)
                                     : INVALID_INDEX;
    int mrIdx        = gm.pbrMetallicRoughness.metallicRoughnessTexture.index;
    mat.metallic_roughness_texid =
        (mrIdx >= 0) ? (imgBase + model.textures[mrIdx].source) : INVALID_INDEX;

    scene.materials.push_back(std::move(mat));
  }
  if (!model.materials.empty()) scene.materialsVersion++;

  // parse each gltf mesh once for instancing across nodes
  std::vector<std::vector<PrimRef>> meshPrims(model.meshes.size());
  for (size_t m = 0; m < model.meshes.size(); ++m) {
    parse_mesh_primitives(scene.meshes, meshPrims[m], model, model.meshes[m],
                          matBase);
  }

  // parse skeletons and actions
  parse_animations(model, scene);

  std::string rootName = std::filesystem::path(path).stem().string();

  Entity root = scene.create(rootName);

  // spawn one animator entity per skin under root
  std::vector<Entity> skinAnimators(model.skins.size());
  for (size_t s = 0; s < model.skins.size(); ++s) {
    std::string name =
        model.skins[s].name.empty() ? "Armature" : model.skins[s].name;
    Entity animEnt = scene.create(name);
    animEnt.add<Animator>(Animator{
        .skelId = skelBase + static_cast<uint32_t>(s),
    });
    scene.set_parent(animEnt, root);
    skinAnimators[s] = animEnt;
  }

  // spawn gltf node hierarchy directly into scene
  bool camFound = false;
  auto visit    = [&](auto&& self, int gltfNodeIdx, Entity parent) -> void {
    const auto& n = model.nodes[gltfNodeIdx];
    std::string nodeName =
        n.name.empty() ? ("Node_" + std::to_string(gltfNodeIdx)) : n.name;
    Entity ent = scene.create(nodeName);

    // gltf 2.0 spec: ignore node transform on skinned meshes
    if (n.skin < 0) extract_node_trs(n, ent.transform());
    scene.set_parent(ent, parent);

    if (n.light >= 0 && static_cast<size_t>(n.light) < model.lights.size()) {
      const auto& gl = model.lights[n.light];
      ent.add<Light>(Light{
             .type      = (gl.type == "directional") ? LightType::DIRECTIONAL
                          : (gl.type == "spot")      ? LightType::SPOT
                                                     : LightType::POINT,
             .color     = {static_cast<float>(gl.color[0]),
                        static_cast<float>(gl.color[1]),
                        static_cast<float>(gl.color[2])},
             .range     = static_cast<float>(gl.range),
             .intensity = static_cast<float>(gl.intensity),
      });
    }

    if (n.camera >= 0 && static_cast<size_t>(n.camera) < model.cameras.size()) {
      const auto& gc = model.cameras[n.camera];
      if (gc.type == "perspective") {
        float fovDeg   = glm::degrees(static_cast<float>(gc.perspective.yfov));
        bool isPrimary = (n.name == "cam.active");
        ent.add<CameraComp>(CameraComp{
               .fovYDeg = fovDeg,
               .primary = isPrimary,
        });
        if (isPrimary) camFound = true;
      }
    }

    if (n.mesh < 0 && n.light < 0 && n.camera < 0 && !n.name.empty()) {
      ent.add<FuncPoint>();
    }

    entt::entity animId = (n.skin >= 0) ? skinAnimators[n.skin].id : entt::null;
    if (n.mesh >= 0) {
      const auto& prims = meshPrims[n.mesh];
      if (prims.size() == 1) {
        ent.add<MeshRef>(MeshRef{
               .meshId   = prims[0].meshId,
               .matId    = prims[0].matId,
               .animator = animId,
        });
      } else {
        for (size_t p = 0; p < prims.size(); ++p) {
          Entity primEnt = scene.create(nodeName + "_p" + std::to_string(p));
          primEnt.add<MeshRef>(MeshRef{
                 .meshId   = prims[p].meshId,
                 .matId    = prims[p].matId,
                 .animator = animId,
          });
          scene.set_parent(primEnt, ent);
        }
      }
    }

    for (int childIdx : n.children)
      self(self, childIdx, ent);
  };

  if (model.defaultScene >= 0 &&
      static_cast<size_t>(model.defaultScene) < model.scenes.size()) {
    for (int rootNodeIdx : model.scenes[model.defaultScene].nodes) {
      visit(visit, rootNodeIdx, root);
    }
  }

  sys::update_transforms(scene);

  // initialize scene.active_cam from primary camera entity if found
  if (camFound) {
    for (auto [e, tf, cam] : scene.view<Transform, CameraComp>().each()) {
      if (!cam.primary) continue;
      scene.active_cam =
          Camera(glm::quat_cast(tf.world), glm::vec3(tf.world[3]), cam.fovYDeg);
      break;
    }
  }

  return root;
}

}  // namespace xev::io

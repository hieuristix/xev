#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <limits>
#include <string_view>

#include <tiny_gltf.h>
#include <glm/gtc/type_ptr.hpp>
#include <nlohmann/json.hpp>

#include <xev/animation/interp.h>
#include <xev/animation/math.h>
#include <xev/filesystem/fs.h>
#include <xev/gameplay/funcpoint.h>
#include <xev/logger.h>
#include <xev/resource/image.h>
#include <xev/resource/scene.h>
#include <xev/resource_manager.h>
#include <xev/util/serialize.h>
#include <xev/util/string_hash.h>

namespace xev {

Scene::Scene() {}

void Scene::parse_mesh(std::vector<Mesh>& meshes,
                       const tinygltf::Model& model,
                       const tinygltf::Node& node,
                       const glm::mat4& model_mat) const {
  std::string name = node.name;

  const tinygltf::Mesh& gltf_mesh = model.meshes[node.mesh];

  for (const tinygltf::Primitive& pri : gltf_mesh.primitives) {
    if (pri.mode != -1 && pri.mode != TINYGLTF_MODE_TRIANGLES) {
      XEV_WARN("Skiipping non-triangle primitive in mesh '{}'", name);
      continue;
    }

    auto pos_it = pri.attributes.find("POSITION");
    if (pos_it == pri.attributes.end()) {
      XEV_WARN("Primitive missing POSITION in mesh '{}'", name);
      continue;
    }

    std::vector<glm::vec3> positions;
    std::vector<glm::vec3> normals;
    std::vector<glm::vec2> uvs;
    std::vector<glm::uvec3> faces;
    uint32_t mat_id =
        (pri.material >= 0) ? static_cast<uint32_t>(pri.material) : 0;

    {  // positions
      const tinygltf::Accessor& pos_acc = model.accessors[pos_it->second];
      const tinygltf::BufferView& pos_bv =
          model.bufferViews[pos_acc.bufferView];
      const tinygltf::Buffer& pos_buf = model.buffers[pos_bv.buffer];
      const int pos_stride = pos_acc.ByteStride(pos_bv);
      const unsigned char* pos_data =
          pos_buf.data.data() + pos_bv.byteOffset + pos_acc.byteOffset;

      for (size_t i = 0; i < pos_acc.count; ++i) {
        const float* v =
            reinterpret_cast<const float*>(pos_data + i * pos_stride);
        // glTF RUB → RDF: negate Y and Z
        positions.emplace_back(v[0], -v[1], -v[2]);
      }
    }

    {  // normals
      auto nrm_it = pri.attributes.find("NORMAL");
      if (nrm_it != pri.attributes.end()) {
        const tinygltf::Accessor& nrm_acc = model.accessors[nrm_it->second];
        const tinygltf::BufferView& nrm_bv =
            model.bufferViews[nrm_acc.bufferView];
        const tinygltf::Buffer& nrm_buf = model.buffers[nrm_bv.buffer];
        const int nrm_stride = nrm_acc.ByteStride(nrm_bv);
        const unsigned char* nrm_data =
            nrm_buf.data.data() + nrm_bv.byteOffset + nrm_acc.byteOffset;

        for (size_t i = 0; i < nrm_acc.count; ++i) {
          const float* n =
              reinterpret_cast<const float*>(nrm_data + i * nrm_stride);
          // glTF RUB → RDF: negate Y and Z
          normals.emplace_back(n[0], -n[1], -n[2]);
        }
      } else {
        // fill with zero normals to keep alignment with vbuff
        for (size_t i = 0; i < positions.size(); ++i) {
          normals.emplace_back(0.0f, 0.0f, 0.0f);
        }
      }
    }

    {  // TEXCOORD_0

      auto uv_it = pri.attributes.find("TEXCOORD_0");
      if (uv_it != pri.attributes.end()) {
        const tinygltf::Accessor& uv_acc = model.accessors[uv_it->second];
        const tinygltf::BufferView& uv_bv =
            model.bufferViews[uv_acc.bufferView];
        const tinygltf::Buffer& uv_buf = model.buffers[uv_bv.buffer];
        const int uv_stride = uv_acc.ByteStride(uv_bv);
        const unsigned char* uv_data =
            uv_buf.data.data() + uv_bv.byteOffset + uv_acc.byteOffset;

        for (size_t i = 0; i < uv_acc.count; ++i) {
          const float* u =
              reinterpret_cast<const float*>(uv_data + i * uv_stride);
          uvs.emplace_back(u[0], u[1]);
        }
      } else {
        // fill with zero UVs to keep alignment with vbuff
        for (size_t i = 0; i < positions.size(); ++i) {
          uvs.emplace_back(0.0f, 0.0f);
        }
      }
    }

    {  // faces
      if (pri.indices >= 0) {
        const tinygltf::Accessor& idx_acc = model.accessors[pri.indices];
        const tinygltf::BufferView& idx_bv =
            model.bufferViews[idx_acc.bufferView];
        const tinygltf::Buffer& idx_buf = model.buffers[idx_bv.buffer];
        const unsigned char* idx_data =
            idx_buf.data.data() + idx_bv.byteOffset + idx_acc.byteOffset;

        std::vector<uint32_t> indices(idx_acc.count);
        switch (idx_acc.componentType) {
          case TINYGLTF_COMPONENT_TYPE_UNSIGNED_BYTE:
            for (size_t i = 0; i < idx_acc.count; ++i)
              indices[i] = idx_data[i];
            break;
          case TINYGLTF_COMPONENT_TYPE_UNSIGNED_SHORT:
            for (size_t i = 0; i < idx_acc.count; ++i)
              indices[i] = reinterpret_cast<const uint16_t*>(idx_data)[i];
            break;
          case TINYGLTF_COMPONENT_TYPE_UNSIGNED_INT:
            for (size_t i = 0; i < idx_acc.count; ++i)
              indices[i] = reinterpret_cast<const uint32_t*>(idx_data)[i];
            break;
          default:
            XEV_WARN("Unsupported index type {} in mesh '{}'",
                     idx_acc.componentType, name);
            continue;
        }

        for (size_t i = 0; i + 2 < indices.size(); i += 3) {
          faces.emplace_back(indices[i], indices[i + 2], indices[i + 1]);
        }
      } else {
        for (uint32_t i = 0; i + 2 < positions.size(); i += 3) {
          faces.emplace_back(i, i + 2, i + 1);
        }
      }
    }

    // palette
    std::vector<glm::uvec4> boneIndices;
    std::vector<glm::vec4> boneWeights;

    {
      auto boneIt = pri.attributes.find("JOINTS_0");
      auto weightIt = pri.attributes.find("WEIGHTS_0");
      if (boneIt != pri.attributes.end() && weightIt != pri.attributes.end()) {
        const auto& b_acc = model.accessors[boneIt->second];
        const auto& b_bv = model.bufferViews[b_acc.bufferView];
        const auto* b_data = model.buffers[b_bv.buffer].data.data() +
                             b_bv.byteOffset + b_acc.byteOffset;
        const int b_stride = b_acc.ByteStride(b_bv);

        const auto& w_acc = model.accessors[weightIt->second];
        const auto& w_bv = model.bufferViews[w_acc.bufferView];
        const auto* w_data = model.buffers[w_bv.buffer].data.data() +
                             w_bv.byteOffset + w_acc.byteOffset;
        const int w_stride = w_acc.ByteStride(w_bv);

        boneIndices.resize(positions.size());
        boneWeights.resize(positions.size());

        for (size_t i = 0; i < positions.size(); ++i) {
          const auto* b_ptr = b_data + i * b_stride;
          if (b_acc.componentType == TINYGLTF_COMPONENT_TYPE_UNSIGNED_BYTE) {
            boneIndices[i] = {b_ptr[0], b_ptr[1], b_ptr[2], b_ptr[3]};
          } else if (b_acc.componentType ==
                     TINYGLTF_COMPONENT_TYPE_UNSIGNED_SHORT) {
            const auto* s = reinterpret_cast<const uint16_t*>(b_ptr);
            boneIndices[i] = {s[0], s[1], s[2], s[3]};
          }

          const auto* w_ptr = w_data + i * w_stride;
          if (w_acc.componentType == TINYGLTF_COMPONENT_TYPE_FLOAT) {
            boneWeights[i] = *reinterpret_cast<const glm::vec4*>(w_ptr);
          } else if (w_acc.componentType ==
                     TINYGLTF_COMPONENT_TYPE_UNSIGNED_BYTE) {
            boneWeights[i] =
                glm::vec4(w_ptr[0], w_ptr[1], w_ptr[2], w_ptr[3]) / 255.0f;
          } else if (w_acc.componentType ==
                     TINYGLTF_COMPONENT_TYPE_UNSIGNED_SHORT) {
            const auto* s = reinterpret_cast<const uint16_t*>(w_ptr);
            boneWeights[i] = glm::vec4(s[0], s[1], s[2], s[3]) / 65535.0f;
          }

          float sum = boneWeights[i].x + boneWeights[i].y + boneWeights[i].z +
                      boneWeights[i].w;
          if (sum > 1e-6f) boneWeights[i] /= sum;
        }
      }
    }

    meshes.push_back(Mesh(name, model_mat, mat_id, std::move(positions),
                          std::move(normals), std::move(uvs), std::move(faces),
                          std::move(boneIndices), std::move(boneWeights)));
  }
}

void Scene::parse_animation(const tinygltf::Model& model) {
  const size_t numNodes = model.nodes.size();

  std::vector<int> parentLookup(numNodes, -1);
  for (size_t parentIdx = 0; parentIdx < numNodes; ++parentIdx) {
    for (int childIdx : model.nodes[parentIdx].children)
      parentLookup[childIdx] = parentIdx;
  }

  auto acc_to_ptr = [&](int accIdx) {
    const auto& acc = model.accessors[accIdx];
    const auto& bv = model.bufferViews[acc.bufferView];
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
    if (n.translation.size() == 3) {
      tr.p = {static_cast<float>(n.translation[0]),
              static_cast<float>(-n.translation[1]),
              static_cast<float>(-n.translation[2])};
    }
    if (n.rotation.size() == 4) {
      tr.r = glm::quat(static_cast<float>(n.rotation[3]),
                       static_cast<float>(n.rotation[0]),
                       static_cast<float>(-n.rotation[1]),
                       static_cast<float>(-n.rotation[2]));
    }
    if (n.scale.size() == 3) {
      tr.s = {static_cast<float>(n.scale[0]), static_cast<float>(n.scale[1]),
              static_cast<float>(n.scale[2])};
    }
    return tr.as_mat();
  };

  // TODO: not sure if allocating by numNodes is worth it compare to
  // the reduction from overhead from unordered_map
  std::vector<uint16_t> jointNode2bone(numNodes, BONE_NO_PARENT);

  for (size_t s = 0; s < model.skins.size(); ++s) {
    const auto& gltfSkin = model.skins[s];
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

    for (uint16_t b = 0; b < numBone; ++b) {
      const int boneNodeIdx = gltfSkin.joints[b];
      const auto& boneNode = model.nodes[boneNodeIdx];
#ifdef XEVDEBUG
      skel.boneNames.push_back(boneNode.name);
#endif

      // parent that is not a bone of this skin -> BONE_NO_PARENT
      const int parentNodeIdx = parentLookup[boneNodeIdx];
      skel.parentIndices[b] =
          (parentNodeIdx < 0) ? BONE_NO_PARENT : jointNode2bone[parentNodeIdx];

      // translate GLTF to XEV coordinate system
      Sim3& bindPose = skel.boneLocal[b];
      if (boneNode.translation.size() == 3)
        bindPose.p = {boneNode.translation[0], -boneNode.translation[1],
                      -boneNode.translation[2]};
      if (boneNode.rotation.size() == 4)
        bindPose.r = glm::quat(boneNode.rotation[3], boneNode.rotation[0],
                               -boneNode.rotation[1], -boneNode.rotation[2]);
      if (boneNode.scale.size() == 3)
        bindPose.s = {boneNode.scale[0], boneNode.scale[1], boneNode.scale[2]};
    }

    // Accumulate non-bone ancestor transform (e.g. Mixamo 0.01 armature scale)
    if (numBone > 0) {
      glm::mat4 ancestorMat(1.0f);
      int curr = parentLookup[gltfSkin.joints[0]];
      while (curr >= 0 && jointNode2bone[curr] == BONE_NO_PARENT) {
        ancestorMat = node_local_xev(curr) * ancestorMat;
        curr = parentLookup[curr];
      }
      skel.rootTransform = ancestorMat;
    }

    // parse skeleton's inverse bind matrices
    if (gltfSkin.inverseBindMatrices >= 0) {
      const auto* ibm = reinterpret_cast<const glm::mat4*>(
          acc_to_ptr(gltfSkin.inverseBindMatrices));
      const glm::mat4 gltf2xev =
          glm::scale(glm::mat4(1.0f), glm::vec3(1.0f, -1.0f, -1.0f));
      for (uint32_t b = 0; b < numBone; ++b)
        skel.invBindMats[b] = gltf2xev * ibm[b] * gltf2xev;
    }

    // puppet: skeleton + skinned meshes
    Puppet pup;
    pup.id = skel.id;
    pup.skeleton_id = skel.id;
    for (const auto& node : model.nodes) {
      if (node.skin == static_cast<int>(s) && node.mesh >= 0)
        pup.mesh_ids.push_back(static_cast<uint32_t>(node.mesh));
    }

    // action: skeleton animation data
    for (size_t i = 0; i < model.animations.size(); ++i) {
      const auto& gltfAnim = model.animations[i];
      float duration = 0.0f;
      bool targetsSkin = false;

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
      act.id = gltfAnim.name.empty() ? static_cast<uint32_t>(i)
                                     : string2hash(gltfAnim.name);
      act.fps = 30.0f;
      act.duration = duration;
      act.numBones = numBone;
      act.numFrames = std::max(
          1u, static_cast<uint32_t>(std::round(duration * act.fps)) + 1);
      act.track.resize(static_cast<size_t>(act.numFrames) * numBone);

      // Fill every frame with bind pose as fallback for unanimated channels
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

        const auto& samp = gltfAnim.samplers[ch.sampler];
        const auto& inAcc = model.accessors[samp.input];
        if (inAcc.count == 0) continue;

        const auto* times =
            reinterpret_cast<const float*>(acc_to_ptr(samp.input));
        const auto* vals =
            reinterpret_cast<const float*>(acc_to_ptr(samp.output));
        const bool isCubic = (samp.interpolation == "CUBICSPLINE");
        const bool isStep = (samp.interpolation == "STEP");
        const size_t comps = (ch.target_path == "rotation") ? 4 : 3;
        const size_t stride = isCubic ? comps * 3 : comps;
        const size_t valOff = isCubic ? comps : 0;

        for (uint32_t f = 0; f < act.numFrames; ++f) {
          float t = static_cast<float>(f) / act.fps;
          size_t k0 = 0;
          size_t k1 = 0;
          float alpha = 0.0f;
          if (t <= times[0]) {
            k0 = k1 = 0;
          } else if (t >= times[inAcc.count - 1]) {
            k0 = k1 = inAcc.count - 1;
          } else {
            const float* it = std::upper_bound(times, times + inAcc.count, t);
            k1 = static_cast<size_t>(it - times);
            k0 = k1 - 1;
            float dt = times[k1] - times[k0];
            alpha = (!isStep && dt > 1e-6f) ? (t - times[k0]) / dt : 0.0f;
          }

          const float* v0 = vals + k0 * stride + valOff;
          const float* v1 = vals + k1 * stride + valOff;
          Sim3& dst = act.track[static_cast<size_t>(f) * numBone + b];

          if (ch.target_path == "translation") {
            glm::vec3 p0{v0[0], -v0[1], -v0[2]};
            glm::vec3 p1{v1[0], -v1[1], -v1[2]};
            dst.p = glm::mix(p0, p1, alpha);
          } else if (ch.target_path == "rotation") {
            glm::quat q0{v0[3], v0[0], -v0[1], -v0[2]};
            glm::quat q1{v1[3], v1[0], -v1[1], -v1[2]};
            dst.r = nlerp(q0, q1, alpha);
          } else if (ch.target_path == "scale") {
            glm::vec3 s0{v0[0], v0[1], v0[2]};
            glm::vec3 s1{v1[0], v1[1], v1[2]};
            dst.s = glm::mix(s0, s1, alpha);
          }
        }
      }

      XEV_INFO("Parsed action '{}' ({} frames, {:.2f}s)", gltfAnim.name,
               act.numFrames, act.duration);
      pup.actions.push_back(act.id);
      actions.push_back(std::move(act));
    }

    skeletons.push_back(std::move(skel));
    puppets.push_back(std::move(pup));
  }
}

void Scene::load_gltf(const FileSystem& fileSys,
                      std::string_view filepath,
                      uint32_t idxOffset_) {
  idxOffset = idxOffset_;

  tinygltf::Model model;
  tinygltf::TinyGLTF loader;
  std::string err;
  std::string warn;

  std::vector<uint8_t> gltfData = fileSys.read(filepath);
  fileSys.attach(loader);

  bool ret = false;
  if (filepath.length() >= 4 &&
      filepath.substr(filepath.length() - 4) == ".glb") {
    ret = loader.LoadBinaryFromMemory(
        &model, &err, &warn, gltfData.data(),
        static_cast<unsigned int>(gltfData.size()), "");
  } else {
    ret = loader.LoadASCIIFromString(
        &model, &err, &warn, reinterpret_cast<const char*>(gltfData.data()),
        static_cast<unsigned int>(gltfData.size()), "");
  }

  if (!warn.empty()) XEV_WARN("glTF Warning: {}", warn);
  if (!err.empty()) XEV_ERROR("glTF Error: {}", err);
  if (!ret) return;

  if (on_device()) {
    XEV_ERROR("Loading glTF into an active scene. Please call .release().");
    return;
  }

  // parse light
  for (const auto& gltf_light : model.lights) {
    Light light = {
        .name = gltf_light.name,
        .color =
            {
                static_cast<float>(gltf_light.color[0]),
                static_cast<float>(gltf_light.color[1]),
                static_cast<float>(gltf_light.color[2]),
            },
        .range = static_cast<float>(gltf_light.range),
        .intensity = static_cast<float>(gltf_light.intensity),
        // .type = TODO
    };
    lights.emplace_back(light);
  };

  // parsing material
  for (const auto& gltf_mat : model.materials) {
    Material mat;
    mat.name = gltf_mat.name;
    mat.albedo = Color4<uint8_t>(gltf_mat.pbrMetallicRoughness.baseColorFactor);
    mat.metal_coef =
        static_cast<float>(gltf_mat.pbrMetallicRoughness.metallicFactor);
    mat.rough_coef =
        static_cast<float>(gltf_mat.pbrMetallicRoughness.roughnessFactor);

    int albedo_idx = gltf_mat.pbrMetallicRoughness.baseColorTexture.index;
    mat.albedo_texid =
        (albedo_idx >= 0) ? model.textures[albedo_idx].source : 0xFFFFFFFF;

    int mr_idx = gltf_mat.pbrMetallicRoughness.metallicRoughnessTexture.index;
    mat.metallic_roughness_texid =
        (mr_idx >= 0) ? model.textures[mr_idx].source : 0xFFFFFFFF;
    materials.emplace_back(mat);
  }

  // parsing images
  for (const auto& gltf_img : model.images) {
    if (gltf_img.bits != 8) XEV_INFO("LOADING NON-8BITS IMAGES");
    XEV_INFO("TEXTURE: {}x{}x{} {}-bits", gltf_img.width, gltf_img.height,
             gltf_img.component, gltf_img.bits);
    Image img{static_cast<uint32_t>(gltf_img.width),
              static_cast<uint32_t>(gltf_img.height), VK_FORMAT_R8G8B8A8_SRGB,
              VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT};

    if (gltf_img.component == 3) {
      img.host_data.resize(gltf_img.width * gltf_img.height * 4);
      for (size_t i = 0; i < gltf_img.width * gltf_img.height; ++i) {
        img.host_data[i * 4 + 0] = gltf_img.image[i * 3 + 0];  // R
        img.host_data[i * 4 + 1] = gltf_img.image[i * 3 + 1];  // G
        img.host_data[i * 4 + 2] = gltf_img.image[i * 3 + 2];  // B
        img.host_data[i * 4 + 3] = 255;                        // Alpha
      }
    } else if (gltf_img.component == 4) {
      std::copy(gltf_img.image.begin(), gltf_img.image.end(),
                std::back_inserter(img.host_data));
    } else {
      XEV_WARN("Unsupported channel count: {}", gltf_img.component);
    }
    images.emplace_back(img);
  }

  // parsing skeletons, actions, and puppets
  parse_animation(model);

  // parsing geometry
  std::queue<std::pair<int, glm::mat4>> to_visit;
  for (const int& nidx : model.scenes[model.defaultScene].nodes) {
    to_visit.push({nidx, glm::mat4(1.0f)});
  }

  bool cam_found = false;
  while (!to_visit.empty()) {
    auto [node_idx, parent_mat] = to_visit.front();
    to_visit.pop();
    const tinygltf::Node& node = model.nodes[node_idx];

    XEV_INFO("Node name: {}", node.name);

    glm::mat4 local_mat(1.0f);
    if (node.matrix.size() == 16) {
      // glTF stores column-major, same as glm
      local_mat = glm::make_mat4(node.matrix.data());
    } else {
      glm::vec3 pos{0.0f};
      glm::quat rot{1.0f, 0.0f, 0.0f, 0.0f};
      glm::vec3 scale{1.0f};

      if (node.translation.size() == 3) {
        // glTF RUB → RDF: negate Y and Z
        pos = glm::vec3(node.translation[0], -node.translation[1],
                        -node.translation[2]);
      }
      if (node.rotation.size() == 4) {
        // glTF RUB → RDF: negate Y and Z of quaternion imaginary part
        rot = glm::quat(node.rotation[3], node.rotation[0], -node.rotation[1],
                        -node.rotation[2]);
      }
      if (node.scale.size() == 3) {
        scale = glm::vec3(node.scale[0], node.scale[1], node.scale[2]);
      }

      glm::mat4 T = glm::translate(glm::mat4(1.0f), pos);
      glm::mat4 R = glm::mat4_cast(rot);
      glm::mat4 S = glm::scale(glm::mat4(1.0f), scale);
      local_mat = T * R * S;
    }

    glm::mat4 abs_mat = parent_mat * local_mat;

    // parse camera
    if (node.camera != -1 && node.name == "cam.active") {
      tinygltf::Camera camera = model.cameras[node.camera];
      XEV_ASSERT(camera.type == "perspective");
      // Extract position and rotation from the absolute matrix
      glm::vec3 abs_pos = glm::vec3(abs_mat[3]);
      glm::quat abs_rot = glm::quat_cast(abs_mat);
      XEV_INFO("Camera yfov {}", camera.perspective.yfov);
      float yfov_deg =
          glm::degrees(static_cast<float>(camera.perspective.yfov));
      active_cam = Camera(abs_rot, abs_pos, yfov_deg);
      if (camera.perspective.aspectRatio > 0.0) {
        active_cam.set_aspect(
            static_cast<float>(camera.perspective.aspectRatio));
      }
      XEV_INFO("Camera zfar {}, znear {}", active_cam.far, active_cam.near);
      cam_found = true;
    }

    // parse geometries
    if (node.mesh != -1) {
      // glTF 2.0 spec: ignore node transform on skinned meshes
      glm::mat4 mesh_mat = (node.skin != -1) ? glm::mat4(1.0f) : abs_mat;
      parse_mesh(meshes, model, node, mesh_mat);
    }

    // parse light
    if (node.light != -1) {
      lights[node.light].position = glm::vec3(abs_mat[3]);
      lights[node.light].direction = glm::normalize(glm::vec3(abs_mat[2]));
    }

    // parse functional points
    bool is_empty = (node.mesh == -1 && node.camera == -1 && node.light == -1);
    if (is_empty && !node.name.empty()) {
      glm::vec3 loc = glm::vec3(abs_mat[3]);
      FuncPoint fp{node.name, loc};
      funcPoints.push_back(fp);
      XEV_INFO("Found funcPoint {} at {} {} {}", node.name, loc[0], loc[1],
               loc[2]);
    }

    for (const int& child : node.children) {
      to_visit.push({child, abs_mat});
    }
  }

  // parse default cam
  if (!cam_found) {
    XEV_WARN("No active camera found! Creating default fly cam.");
    active_cam = Camera();
    active_cam.pos = glm::vec3(0.0f, 0.0f, -5.0f);
  }
}

uint64_t Scene::size_device() const {
  uint64_t total_size = 0;
  for (const auto& mesh : meshes) {
    total_size += mesh.size_device();
  }
  return total_size;
}

bool Scene::on_device() const {
  if (meshes.size() == 0) return false;

  bool res = true;
  for (const auto& mesh : meshes) {
    res &= mesh.on_device();
  }
  return res;
}

void Scene::alloc(const ResourceManager& manager) {
  bufScene.size = sizeof(SceneBuffer);
  manager.alloc(bufScene);

  if (!lights.empty()) {
    bufLights.size = sizeof(LightGPU) * lights.size();
    manager.alloc(bufLights);
  }

  if (!materials.empty()) {
    bufMaterials.size = sizeof(MaterialGPU) * materials.size();
    manager.alloc(bufMaterials);
  }

  for (auto& tex : images) {
    if (!tex.on_device()) manager.alloc(tex);
  }
  for (auto& mesh : meshes) {
    if (!mesh.on_device()) mesh.alloc(manager);
  }
}

void Scene::free(const ResourceManager& manager) {
  manager.free(bufScene);
  manager.free(bufLights);
  manager.free(bufMaterials);

  for (auto& tex : images) {
    if (tex.on_device()) manager.free(tex);
  }

  for (auto& mesh : meshes) {
    if (mesh.on_device()) mesh.free(manager);
  }
}

void Scene::upload_images(const ResourceManager& manager,
                          const HotExec& hot_exec) {
  std::vector<Buffer> stagings;
  for (auto& img : images) {
    uint64_t size = img.width * img.height * 4;
    Buffer staging{
        size,
        VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
        VMA_MEMORY_USAGE_AUTO,
    };
    manager.alloc(staging);

    staging.write(img.host_data.data(), size);
    stagings.emplace_back(staging);
  }

  hot_exec.run([&](const VkCommandBuffer cmdbuf) {
    for (uint32_t i = 0; i < images.size(); i++) {
      auto& img = images[i];
      img.layout = VK_IMAGE_LAYOUT_UNDEFINED;
      img.update_layout(cmdbuf, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);

      VkBufferImageCopy reg = {
          .bufferOffset = 0,
          .bufferRowLength = 0,
          .bufferImageHeight = 0,
          .imageSubresource =
              {
                  .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
                  .mipLevel = 0,
                  .baseArrayLayer = 0,
                  .layerCount = 1,
              },
          .imageOffset = {0, 0, 0},
          .imageExtent =
              {
                  static_cast<uint32_t>(img.width),
                  static_cast<uint32_t>(img.height),
                  1,
              },
      };
      vkCmdCopyBufferToImage(cmdbuf, stagings[i].buffer, img.image,
                             VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &reg);

      img.update_layout(cmdbuf, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    }
  });

  for (auto& staging : stagings)
    manager.free(staging);
}

void Scene::upload_meshes(const ResourceManager& manager,
                          const HotExec& hot_exec) {
  for (auto& mesh : meshes)
    mesh.upload(manager, hot_exec);
}

void Scene::upload_lights(const ResourceManager& manager,
                          const HotExec& hot_exec) {
  if (lights.empty()) return;

  uint64_t size = lights.size() * sizeof(LightGPU);
  Buffer staging{size, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, VMA_MEMORY_USAGE_AUTO};
  manager.alloc(staging);

  XEV_INFO("UPLOADING {} LIGHT(S)", lights.size());
  {
    LightGPU* map_ = static_cast<LightGPU*>(staging.alloc_info.pMappedData);
    // uint64_t offset_ = 0;
    for (uint32_t i = 0; i < lights.size(); i++) {
      map_[i] = {
          .type = static_cast<uint32_t>(lights[i].type),
          .position = lights[i].position,
          .direction = lights[i].direction,
          .color = lights[i].color,
          .range = lights[i].range,
          .intensity = lights[i].intensity,
          .offset = lights[i].offset,
          .shadowmap_id = lights[i].shadowmap_id,
      };
      // memcpy((char*)map_ + offset_, &lights[i], sizeof(Light));
      // offset_ += sizeof(Light);
    }
  }

  bufLights.size = size;
  hot_exec.run([&](const VkCommandBuffer cmdbuf) {
    const VkBufferCopy reg = {
        .srcOffset = 0,
        .dstOffset = 0,
        .size = size,
    };
    vkCmdCopyBuffer(cmdbuf, staging.buffer, bufLights.buffer, 1, &reg);
  });

  manager.free(staging);
}

void Scene::upload_materials(const ResourceManager& manager,
                             const HotExec& hot_exec) {
  if (materials.empty()) return;

  uint64_t size = materials.size() * sizeof(MaterialGPU);
  Buffer staging{size, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, VMA_MEMORY_USAGE_AUTO};
  manager.alloc(staging);

  {
    MaterialGPU* map_ =
        static_cast<MaterialGPU*>(staging.alloc_info.pMappedData);
    uint64_t offset_ = 0;
    for (uint32_t i = 0; i < materials.size(); i++) {
      uint32_t albedo_id = (materials[i].albedo_texid != 0xFFFFFFFF)
                               ? (materials[i].albedo_texid + idxOffset)
                               : 0xFFFFFFFF;
      uint32_t mr_id = (materials[i].metallic_roughness_texid != 0xFFFFFFFF)
                           ? (materials[i].metallic_roughness_texid + idxOffset)
                           : 0xFFFFFFFF;
      map_[i] = {
          .albedo = materials[i].albedo,
          .metal_coef = materials[i].metal_coef,
          .rough_coef = materials[i].rough_coef,
          .emiss_coef = materials[i].emiss_coef,
          .albedo_texid = albedo_id,
          .metallic_roughness_texid = mr_id,
      };
      // memcpy((char*)map_ + offset_, (void*)&materials[i], sizeof(Material));
      // offset_ += sizeof(Material);
    }
  }

  bufMaterials.size = size;
  hot_exec.run([&](const VkCommandBuffer cmdbuf) {
    const VkBufferCopy reg = {
        .srcOffset = 0,
        .dstOffset = 0,
        .size = size,
    };
    vkCmdCopyBuffer(cmdbuf, staging.buffer, bufMaterials.buffer, 1, &reg);
  });

  manager.free(staging);
}

void Scene::upload_scene(const ResourceManager& manager,
                         const HotExec& hot_exec) {
  uint64_t size = sizeof(SceneBuffer);
  Buffer staging{size, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, VMA_MEMORY_USAGE_AUTO};
  manager.alloc(staging);

  staging.write(&scene_buffer, size);

  bufScene.size = size;
  hot_exec.run([&](const VkCommandBuffer cmdbuf) {
    const VkBufferCopy reg = {
        .srcOffset = 0,
        .dstOffset = 0,
        .size = size,
    };
    vkCmdCopyBuffer(cmdbuf, staging.buffer, bufScene.buffer, 1, &reg);
  });

  manager.free(staging);
}

void Scene::upload(const ResourceManager& manager, const HotExec& hot_exec) {
  upload_meshes(manager, hot_exec);
  upload_images(manager, hot_exec);
  upload_lights(manager, hot_exec);
  upload_materials(manager, hot_exec);

  scene_buffer.exposure = active_cam.exposure();
  scene_buffer.light_buffer_address = bufLights.addr;
  scene_buffer.num_lights = lights.size();
  scene_buffer.material_buffer_address = bufMaterials.addr;
  upload_scene(manager, hot_exec);
}

void Scene::bind(const GlobalDescriptorSet& desc_set) {
  for (uint32_t i = 0; i < images.size(); i++) {
    desc_set.set(images[i], i + idxOffset);
    XEV_INFO("ADDING IMAGE {} TO DESCRIPTOR SET", i);
  }
}

void Scene::bind(const GlobalDescriptorSet& desc_set, uint32_t startIdx) {
  for (uint32_t i = 0; i < images.size(); i++) {
    desc_set.set(images[i], i + startIdx);
    XEV_INFO("ADDING IMAGE {} TO DESCRIPTOR SET", i);
  }
}

void Scene::create_test_triangle() {
  XEV_INFO("Created test triangle.");
  XEV_ASSERT(meshes.size() == 0);

  {
    glm::mat4 model_mat = glm::mat4(1.0);
    std::vector<glm::vec3> p = {
        glm::vec3(0.0f, 0.5f, 1.0f),
        glm::vec3(-0.5f, -0.5f, 1.0f),
        glm::vec3(0.5f, -0.5f, 1.0f),
    };
    std::vector<glm::vec3> n = {
        glm::vec3(0.0f, 0.0f, -1.0f),
        glm::vec3(0.0f, 0.0f, -1.0f),
        glm::vec3(0.0f, 0.0f, -1.0f),
    };
    std::vector<glm::vec2> u = {
        glm::vec2(0.0f, 0.5f),
        glm::vec2(1.0f, 0.0f),
        glm::vec2(1.0f, 1.0f),
    };
    std::vector<glm::uvec3> f = {
        glm::uvec3(0, 1, 2),
    };
    uint32_t mat_id = 0;
    Mesh trichen("trichen", model_mat, mat_id, p, n, u, f);
    meshes.emplace_back(trichen);
  }

  {
    glm::quat r = glm::quat();
    glm::vec3 p = glm::vec3();
    active_cam = Camera(r, p, 90.0f);
  }
}

void Scene::destroy(const ResourceManager& manager) {
  free(manager);
  meshes.clear();
}

void Scene::save_bin(const std::filesystem::path& outFile) {
  auto [data, out] = zpp::bits::data_out();
  out(XBSCENE_MAGIC, XBSCENE_VERSION, *this).or_throw();

  std::ofstream file(outFile, std::ios::binary | std::ios::trunc);
  XEV_ASSERT(file.is_open(), "Failed to open output .xbscene file!");
  file.write(reinterpret_cast<const char*>(data.data()), data.size());
}

void Scene::load_bin(const std::filesystem::path& inFile) {
  std::ifstream file(inFile, std::ios::binary | std::ios::ate);
  XEV_ASSERT(file.is_open(), "Failed to open input .xbscene file!");

  std::vector<std::byte> data(static_cast<size_t>(file.tellg()));
  file.seekg(0);
  file.read(reinterpret_cast<char*>(data.data()), data.size());

  std::array<char, 4> magic{};
  uint32_t version = 0;
  zpp::bits::in in{data};
  in(magic, version).or_throw();
  XEV_ASSERT(magic == XBSCENE_MAGIC && version == XBSCENE_VERSION,
             "Invalid .xbscene header!");
  in(*this).or_throw();
}

void Scene::load_anim_metadata(const FileSystem& fileSys,
                               std::string_view filepath) {
  if (!fileSys.exists(filepath)) return;

  std::vector<uint8_t> buffer = fileSys.read(filepath);
  if (buffer.empty()) return;

  try {
    nlohmann::json root = nlohmann::json::parse(buffer.begin(), buffer.end());

    if (root.contains("actions") && root["actions"].is_array()) {
      for (const auto& actJson : root["actions"]) {
        Action act;
        act.id = actJson.value("id", 0);
        if (act.id == 0 && actJson.contains("name")) {
          act.id = string2hash(actJson["name"].get<std::string>());
        }
#ifdef XEVDEBUG
        if (actJson.contains("name")) {
          debugNames[act.id] = actJson["name"].get<std::string>();
        }
#endif
        actions.emplace_back(std::move(act));
      }
    }

    if (root.contains("puppets") && root["puppets"].is_array()) {
      for (const auto& pupJson : root["puppets"]) {
        Puppet pup;
        pup.id = pupJson.value("id", 0);
        if (pup.id == 0 && pupJson.contains("name")) {
          pup.id = string2hash(pupJson["name"].get<std::string>());
        }
#ifdef XEVDEBUG
        if (pupJson.contains("name")) {
          debugNames[pup.id] = pupJson["name"].get<std::string>();
        }
#endif
        if (pupJson.contains("actions") && pupJson["actions"].is_array()) {
          for (const auto& aID : pupJson["actions"])
            pup.actions.push_back(aID.get<uint32_t>());
        }
        puppets.emplace_back(pup);
      }
    }
    XEV_INFO("Loaded animation metadata: {} puppets, {} actions",
             puppets.size(), actions.size());

  } catch (const std::exception& e) {
    XEV_ERROR("Failed to load animation: {}\n{}\n", filepath, e.what());
  }
}

}  // namespace xev

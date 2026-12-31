#include <fstream>
#include <optional>

#include <xev/filesystem/fs.h>
#include <xev/io/xscene.h>
#include <xev/logger.h>
#include <xev/scene/scene.h>
#include <xev/scene/systems.h>
#include <xev/util/serialize.h>

namespace xev::io {
namespace {

struct MeshRefRecord {
  uint32_t meshId       = INVALID_INDEX;
  uint32_t matId        = 0;
  uint64_t animatorUuid = 0;
  bool visible          = true;
};

struct AnimatorRecord {
  uint32_t skelId   = INVALID_INDEX;
  uint32_t actionId = INVALID_INDEX;
  float time        = 0.0f;
  bool playing      = true;
  bool looping      = true;
};

struct EntityRecord {
  uint64_t uuid       = 0;
  uint64_t parentUuid = 0;
  std::string name;
  glm::vec3 pos{0.0f};
  glm::quat rot{1.0f, 0.0f, 0.0f, 0.0f};
  glm::vec3 scale{1.0f};

  std::optional<MeshRefRecord> mesh;
  std::optional<AnimatorRecord> animator;
  std::optional<Light> light;
  std::optional<CameraComp> camera;
  bool isFuncPoint = false;
  std::optional<Trigger> trigger;
};

std::vector<EntityRecord> pack_entities(const Scene& scene) {
  std::vector<EntityRecord> records;

  for (auto [e, id, name, tf, h] :
       scene.view<Id, Name, Transform, Hierarchy>().each()) {
    EntityRecord rec;
    rec.uuid = id.uuid;
    rec.parentUuid =
        (h.parent != entt::null) ? scene.registry.get<Id>(h.parent).uuid : 0;
    rec.name  = name.value;
    rec.pos   = tf.pos;
    rec.rot   = tf.rot;
    rec.scale = tf.scale;

    if (const auto* mr = scene.registry.try_get<MeshRef>(e)) {
      uint64_t animUuid = (mr->animator != entt::null)
                              ? scene.registry.get<Id>(mr->animator).uuid
                              : 0;

      rec.mesh = MeshRefRecord{
          .meshId       = mr->meshId,
          .matId        = mr->matId,
          .animatorUuid = animUuid,
          .visible      = mr->visible,
      };
    }

    if (const auto* an = scene.registry.try_get<Animator>(e)) {
      rec.animator = AnimatorRecord{
          .skelId   = an->skelId,
          .actionId = an->actionId,
          .time     = an->time,
          .playing  = an->playing,
          .looping  = an->looping,
      };
    }

    if (const auto* li = scene.registry.try_get<Light>(e)) rec.light = *li;
    if (const auto* ca = scene.registry.try_get<CameraComp>(e))
      rec.camera = *ca;
    if (scene.registry.all_of<FuncPoint>(e)) rec.isFuncPoint = true;
    if (const auto* tr = scene.registry.try_get<Trigger>(e)) rec.trigger = *tr;

    records.push_back(std::move(rec));
  }

  return records;
}

void unpack_entities(const std::vector<EntityRecord>& records, Scene& scene) {
  scene.clear_entities();

  for (const auto& rec : records) {
    Entity e = scene.create(rec.name, rec.uuid);
    auto& tf = e.transform();
    tf.pos   = rec.pos;
    tf.rot   = rec.rot;
    tf.scale = rec.scale;

    if (rec.mesh) {
      e.add<MeshRef>(MeshRef{
          .meshId  = rec.mesh->meshId,
          .matId   = rec.mesh->matId,
          .visible = rec.mesh->visible,
      });
    }

    if (rec.animator) {
      e.add<Animator>(Animator{
          .skelId   = rec.animator->skelId,
          .actionId = rec.animator->actionId,
          .time     = rec.animator->time,
          .playing  = rec.animator->playing,
          .looping  = rec.animator->looping,
      });
    }

    if (rec.light) e.add<Light>(*rec.light);
    if (rec.camera) e.add<CameraComp>(*rec.camera);
    if (rec.isFuncPoint) e.add<FuncPoint>();
    if (rec.trigger) e.add<Trigger>(*rec.trigger);
  }

  // resolve parent and skinned animator links after all entities exist
  for (const auto& rec : records) {
    Entity e = scene.find(rec.uuid);
    if (!e) continue;

    if (rec.parentUuid != 0) {
      if (Entity parent = scene.find(rec.parentUuid)) {
        scene.set_parent(e, parent);
      }
    }

    if (rec.mesh && rec.mesh->animatorUuid != 0) {
      if (Entity anim = scene.find(rec.mesh->animatorUuid)) {
        e.get<MeshRef>().animator = anim.id;
      }
    }
  }

  sys::update_transforms(scene);
}

}  // namespace

std::vector<std::byte> serialize_entities(const Scene& scene) {
  auto records     = pack_entities(scene);
  auto [data, out] = zpp::bits::data_out();
  out(records).or_throw();
  return std::move(data);
}

void deserialize_entities(std::span<const std::byte> data, Scene& scene) {
  std::vector<EntityRecord> records;
  zpp::bits::in in{data};
  in(records).or_throw();
  unpack_entities(records, scene);
}

void save_xscene(const Scene& scene, const std::filesystem::path& outFile) {
  auto records     = pack_entities(scene);
  auto [data, out] = zpp::bits::data_out();
  out(XSCENE_MAGIC, XSCENE_VERSION, scene.env, scene.active_cam, scene.meshes,
      scene.materials, scene.images, scene.skeletons, scene.actions, records)
      .or_throw();

  std::ofstream file(outFile, std::ios::binary | std::ios::trunc);
  XEV_ASSERT(file.is_open(), "Failed to open output .xscene file!");
  file.write(reinterpret_cast<const char*>(data.data()), data.size());
}

void load_xscene(const FileSystem& fs, std::string_view path, Scene& scene) {
  std::vector<uint8_t> raw = fs.read(path);
  std::span<const std::byte> bytes(
      reinterpret_cast<const std::byte*>(raw.data()), raw.size());

  std::array<char, 4> magic{};
  uint32_t version = 0;
  std::vector<EntityRecord> records;

  scene.clear();

  zpp::bits::in in{bytes};
  in(magic, version).or_throw();
  XEV_ASSERT(magic == XSCENE_MAGIC && version == XSCENE_VERSION,
             "Invalid .xscene header!");
  in(scene.env, scene.active_cam, scene.meshes, scene.materials, scene.images,
     scene.skeletons, scene.actions, records)
      .or_throw();

  scene.imageTexIds.assign(scene.images.size(), INVALID_INDEX);
  scene.materialsVersion++;
  unpack_entities(records, scene);
}

}  // namespace xev::io

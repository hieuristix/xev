#pragma once
#include <entt/entt.hpp>
#include <string>
#include <utility>

#include <xev/scene/components.h>

namespace xev {

// thin value handle over (entt::entity, entt::registry*) with zero overhead
struct Entity {
  entt::entity id     = entt::null;
  entt::registry* reg = nullptr;

  Entity() = default;

  Entity(entt::entity id_, entt::registry* reg_) : id(id_), reg(reg_) {}

  bool valid() const { return reg != nullptr && reg->valid(id); }

  explicit operator bool() const { return valid(); }

  bool operator==(const Entity& o) const { return id == o.id && reg == o.reg; }

  template <typename T, typename... Args>
  decltype(auto) add(Args&&... args) const {
    return reg->emplace_or_replace<T>(id, std::forward<Args>(args)...);
  }

  template <typename T>
  bool has() const {
    return reg->all_of<T>(id);
  }

  template <typename T>
  T& get() const {
    return reg->get<T>(id);
  }

  template <typename T>
  T* try_get() const {
    return reg->try_get<T>(id);
  }

  template <typename T>
  void remove() const {
    reg->remove<T>(id);
  }

  Transform& transform() const { return get<Transform>(); }

  std::string& name() const { return get<Name>().value; }

  uint64_t uuid() const { return get<Id>().uuid; }

  glm::vec3 world_pos() const { return glm::vec3(get<Transform>().world[3]); }
};

}  // namespace xev

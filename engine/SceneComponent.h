#pragma once

#include <type_traits>

#include "EntityManager.h"

namespace ECSEngine {

enum class SceneMode { Menu, Playing, Paused, Won };

struct SceneComponent {
    SceneMode mode{SceneMode::Menu};
};

template <typename... Components>
bool IsGameplayActive(EntityManager<Components...>& entities) {
    if constexpr ((std::is_same_v<SceneComponent, Components> || ...)) {
        for (const Entity& entity : entities) {
            const EntityID id = entity.GetID();
            if (entities.IsValid(id) && entities.template HasComponent<SceneComponent>(id)) {
                return entities.template GetComponent<SceneComponent>(id).mode ==
                       SceneMode::Playing;
            }
        }
    }
    return true;
}

}  // namespace ECSEngine

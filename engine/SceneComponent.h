#pragma once

#include "EntityManager.h"

namespace ECSEngine {

enum class SceneMode { Playing, Won };

struct SceneComponent {
    SceneMode mode{SceneMode::Playing};
};

template <typename... Components>
bool IsGameplayActive(EntityManager<Components...>& entities) {
    // AI-assisted: a scene with no SceneComponent runs normally.
    if (!EntityManager<Components...>::template SupportsComponent<SceneComponent>()) {
        return true;
    }

    for (const Entity& entity : entities) {
        const auto* scene = entities.template FindComponent<SceneComponent>(entity.GetID());
        if (scene != nullptr) {
            return scene->mode == SceneMode::Playing;
        }
    }
    return true;
}

}  // namespace ECSEngine

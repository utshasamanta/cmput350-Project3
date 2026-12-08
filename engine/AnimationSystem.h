#pragma once

#include "AnimationComponent.h"
#include "SceneComponent.h"
#include "SystemManager.h"

namespace ECSEngine {

template <typename... Components>
class AnimationSystem : public System<Components...> {
public:
    const std::string& GetName() const override {
        static const std::string name("AnimationSystem");
        return name;
    }

    tSystemReturn Run(EngineView<Components...>*, SceneView<Components...>* scene) override {
        auto& entities = scene->GetEntityManager();
        if (!EntityManager<Components...>::template SupportsComponent<AnimationComponent>() ||
            !IsGameplayActive(entities)) {
            return kContinue;
        }

        // AI-assisted: skip entities that have no active animation.
        for (const Entity& entity : entities) {
            auto* animation = entities.template FindComponent<AnimationComponent>(entity.GetID());
            if (animation == nullptr || !animation->playing || animation->frameCount == 0) {
                continue;
            }
            if (++animation->frameTicks < animation->ticksPerFrame) {
                continue;
            }

            animation->frameTicks = 0;
            if (animation->currentFrame + 1 < animation->frameCount) {
                ++animation->currentFrame;
            } else if (animation->loop) {
                animation->currentFrame = 0;
            } else {
                animation->playing = false;
                animation->finished = true;
            }
        }

        return kContinue;
    }
};

}  // namespace ECSEngine

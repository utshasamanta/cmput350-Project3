#pragma once

#include <type_traits>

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
        if (!IsGameplayActive<Components...>(entities)) {
            return kContinue;
        }

        if constexpr ((std::is_same_v<AnimationComponent, Components> || ...)) {
            for (const Entity& entity : entities) {
                const EntityID id = entity.GetID();
                if (!entities.IsValid(id) ||
                    !entities.template HasComponent<AnimationComponent>(id)) {
                    continue;
                }

                auto& animation = entities.template GetComponent<AnimationComponent>(id);
                if (!animation.playing || animation.frameCount == 0) {
                    continue;
                }
                if (++animation.frameTicks < animation.ticksPerFrame) {
                    continue;
                }

                animation.frameTicks = 0;
                if (animation.currentFrame + 1 < animation.frameCount) {
                    ++animation.currentFrame;
                } else if (animation.loop) {
                    animation.currentFrame = 0;
                } else {
                    animation.playing = false;
                    animation.finished = true;
                }
            }
        }

        return kContinue;
    }
};

}  // namespace ECSEngine

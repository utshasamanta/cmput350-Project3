#pragma once

#include "CollisionComponent.h"
#include "EntityManager.h"
#include "LocationComponent.h"
#include "SceneComponent.h"
#include "SystemManager.h"

namespace ECSEngine {

template <typename... Components>
class GravitySystem : public System<Components...> {
public:
    const std::string& GetName() const override {
        static const std::string name("GravitySystem");
        return name;
    }

    tSystemReturn Run(EngineView<Components...>* engine, SceneView<Components...>* scene) override {
        auto& entityManager = engine->GetEntityManager();
        if (!IsGameplayActive<Components...>(entityManager)) {
            return kContinue;
        }

        for (const Entity& entity : entityManager) {
            const EntityID id = entity.GetID();
            if (!entityManager.IsValid(id) ||
                !entityManager.template HasComponent<MovementComponent>(id) ||
                !entityManager.template HasComponent<GravityComponent>(id)) {
                continue;
            }

            auto& gravity = entityManager.template GetComponent<GravityComponent>(id);
            auto& movement = entityManager.template GetComponent<MovementComponent>(id);
            if (gravity.disabledTimer > 0) {
                --gravity.disabledTimer;
                continue;
            }

            bool isOnGround = false;
            if (entityManager.template HasComponent<CollisionComponent>(id)) {
                const auto& collision =
                    entityManager.template GetComponent<CollisionComponent>(id);
                isOnGround = collision.onGround;
            }

            if (isOnGround && movement.velocity.y >= 0.0f) {
                movement.velocity.y = gravity.acceleration.y;
                continue;
            }

            movement.velocity.x += gravity.acceleration.x;
            movement.velocity.y += gravity.acceleration.y *
                                   (movement.velocity.y < 0.0f ? 1.0f : 1.5f);
            if (movement.velocity.y > 35.0f) {
                movement.velocity.y = 35.0f;
            }
        }

        return kContinue;
    }
};

}  // namespace ECSEngine

#pragma once

#include "CollisionComponent.h"
#include "EntityManager.h"
#include "LocationComponent.h"
#include "SceneComponent.h"
#include "SystemManager.h"

namespace ECSEngine {

template <typename... Components>
class CollisionLateSystem : public System<Components...> {
public:
    const std::string& GetName() const override {
        static const std::string name("CollisionLateSystem");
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
                !entityManager.template HasComponent<CollisionComponent>(id) ||
                !entityManager.template HasComponent<LocationComponent>(id)) {
                continue;
            }

            auto& collision = entityManager.template GetComponent<CollisionComponent>(id);
            const auto& location = entityManager.template GetComponent<LocationComponent>(id);
            collision.previousCollisionBox = {
                {location.loc.x + collision.collisionBox.topLeft.x,
                 location.loc.y + collision.collisionBox.topLeft.y},
                collision.collisionBox.width,
                collision.collisionBox.height};
        }
        return kContinue;
    }
};

}  // namespace ECSEngine

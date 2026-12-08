#pragma once

#include <cmath>
#include <cstdint>
#include <vector>

#include "EntityManager.h"
#include "GameComponents.h"
#include "LocationComponent.h"
#include "SpriteComponent.h"

namespace Game {

template <typename... Components>
void UpdateParticles(ECSEngine::EntityManager<Components...>& entities) {
    std::vector<ECSEngine::EntityID> expired;
    for (const ECSEngine::Entity& entity : entities) {
        const auto id = entity.GetID();
        if (!entities.IsValid(id) ||
            !entities.template HasComponent<ParticleComponent>(id)) {
            continue;
        }

        auto& particle = entities.template GetComponent<ParticleComponent>(id);
        --particle.lifetime;
        if (particle.lifetime <= 0) {
            expired.push_back(id);
            continue;
        }
        if (entities.template HasComponent<ECSEngine::SpriteComponent>(id)) {
            auto& sprite = entities.template GetComponent<ECSEngine::SpriteComponent>(id);
            auto tint = particle.tint;
            tint.a = static_cast<std::uint8_t>(255 * particle.lifetime / 18);
            sprite.tint = tint;
        }
    }
    for (const auto id : expired) {
        entities.RemoveEntity(id);
    }
}

template <typename... Components>
void UpdateSpores(ECSEngine::EntityManager<Components...>& entities, int playFrames) {
    for (const ECSEngine::Entity& entity : entities) {
        const auto id = entity.GetID();
        if (!entities.IsValid(id) ||
            !entities.template HasComponent<SporeComponent>(id) ||
            !entities.template HasComponent<ECSEngine::LocationComponent>(id)) {
            continue;
        }

        auto& spore = entities.template GetComponent<SporeComponent>(id);
        auto& location = entities.template GetComponent<ECSEngine::LocationComponent>(id);
        if (--spore.lifetime <= 0) {
            spore.lifetime = spore.maxLifetime;
            spore.baseY = 80.0f + std::fmod(spore.phase * 137.0f, 600.0f);
        }

        location.loc.x += spore.drift;
        if (location.loc.x > 4700.0f) {
            location.loc.x = -100.0f;
        } else if (location.loc.x < -100.0f) {
            location.loc.x = 4700.0f;
        }

        location.loc.y = spore.baseY +
                         std::sin(static_cast<float>(playFrames) * 0.025f + spore.phase) * 14.0f;

        if (entities.template HasComponent<ECSEngine::SpriteComponent>(id)) {
            auto& sprite = entities.template GetComponent<ECSEngine::SpriteComponent>(id);
            auto tint = sf::Color::White;
            tint.a = static_cast<std::uint8_t>(
                60 + static_cast<int>(75.0f * (0.5f + 0.5f * std::sin(static_cast<float>(playFrames) * 0.04f + spore.phase)))
            );
            sprite.tint = tint;
        }
    }
}

}  // namespace Game

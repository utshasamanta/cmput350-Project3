#pragma once

#include "CollisionComponent.h"
#include "EntityManager.h"
#include "InputComponent.h"
#include "LocationComponent.h"

namespace ECSEngine {

// AI-assisted: restore the entity's starting position and reset its physics state.
template <typename... Components>
bool RespawnEntity(EntityManager<Components...>& entities, EntityID id) {
    const auto* respawn = entities.template FindComponent<RespawnComponent>(id);
    auto* location = entities.template FindComponent<LocationComponent>(id);
    if (respawn == nullptr || location == nullptr) {
        return false;
    }

    location->loc = respawn->loc;
    if (auto* movement = entities.template FindComponent<MovementComponent>(id)) {
        movement->velocity = {0.0f, 0.0f};
    }
    // AI-assisted: respawning during a grab cancels its pending release impulse.
    if (auto* input = entities.template FindComponent<InputComponent>(id);
        input != nullptr && input->movementLockFrames > 0) {
        input->movementLockFrames = 0;
        input->releaseVelocity = {};
        if (auto* gravity = entities.template FindComponent<GravityComponent>(id)) {
            gravity->disabledTimer = 0;
        }
    }
    if (auto* collision = entities.template FindComponent<CollisionComponent>(id)) {
        collision->onGround = false;
        collision->onCeiling = false;
        collision->onLeftWall = false;
        collision->onRightWall = false;
        collision->previousCollisionBox = collision->collisionBox;
        collision->previousCollisionBox.topLeft.x += location->loc.x;
        collision->previousCollisionBox.topLeft.y += location->loc.y;
    }
    return true;
}

}  // namespace ECSEngine

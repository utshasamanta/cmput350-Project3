#pragma once

#include <memory>
#include <string>

#include "AnimationComponent.h"
#include "CameraComponent.h"
#include "CollisionComponent.h"
#include "ECSEngine.h"
#include "GameComponents.h"
#include "InputComponent.h"
#include "LocationComponent.h"
#include "SceneComponent.h"
#include "ScoreComponent.h"
#include "SpawnComponent.h"
#include "SpriteComponent.h"

#define GAME_COMPONENTS                                                                        \
    ECSEngine::LocationComponent, ECSEngine::MovementComponent,                                \
        ECSEngine::CollisionComponent, ECSEngine::SpriteComponent,                             \
        ECSEngine::SpawnComponent, ECSEngine::CameraComponent, ECSEngine::CameraFollower,      \
        ECSEngine::InputComponent, ECSEngine::GravityComponent, ECSEngine::CameraShake,        \
        ECSEngine::ScoreComponent, ECSEngine::RespawnComponent,                               \
        ECSEngine::AnimationComponent, ECSEngine::SceneComponent, Game::PlayerComponent,       \
        Game::EnemyComponent, Game::ProjectileComponent, Game::CollectibleComponent,           \
        Game::GateComponent, Game::CombatZoneComponent, Game::PortalComponent,                 \
        Game::ParticleComponent, Game::SporeComponent, Game::GrabberComponent,                 \
        Game::GameSessionComponent, Game::VineComponent

namespace Game {

using Engine = ECSEngine::ECSEngine<GAME_COMPONENTS>;
using EngineView = ECSEngine::EngineView<GAME_COMPONENTS>;
using Scene = ECSEngine::SceneView<GAME_COMPONENTS>;

std::shared_ptr<Scene> CreateStartMenuScene(EngineView& engine, const std::string& resourcePath);

}  // namespace Game

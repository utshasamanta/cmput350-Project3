#pragma once

#include <memory>
#include <stdexcept>
#include <utility>
#include <vector>

#include "Scene.h"
#include "CameraComponent.h"
#include "CollisionComponent.h"
#include "EntityManager.h"
#include "InputComponent.h"
#include "LocationComponent.h"
#include "MathUtil.h"
#include "ScoreComponent.h"
#include "SpawnComponent.h"
#include "SpriteComponent.h"
#include "SystemManager.h"
#include "WindowManager.h"
#include <SFML/Graphics.hpp>
#include <SFML/Window.hpp>

namespace ECSEngine {

template <typename... Components>
class EngineView {
public:
    virtual ~EngineView() = default;
    virtual std::shared_ptr<SceneView<Components...>> GetScene() = 0;
    virtual std::shared_ptr<SceneView<Components...>> MakeScene() = 0;
    virtual void AddScene(std::shared_ptr<SceneView<Components...>> scene) = 0;
    virtual void RemoveCurrentScene() = 0;
    virtual void Close() = 0;
};

template <typename... Components>
class ECSEngine : public EngineView<Components...> {
public:
    ECSEngine(unsigned int width, unsigned int height, const std::string& name);
    ~ECSEngine();

    void Run();

    std::shared_ptr<SceneView<Components...>> GetScene() override {
        if (mScenes.empty()) {
            return nullptr;
        }
        return mScenes.back();
    }

    std::shared_ptr<SceneView<Components...>> MakeScene() override {
        return std::shared_ptr<ECSScene<Components...>>(new ECSScene<Components...>(mWindowManager.GetWindow()));
    }

    void AddScene(std::shared_ptr<SceneView<Components...>> scene) override {
        if (!scene) {
            throw std::invalid_argument("Cannot add null scene");
        }
        mNewScenes.push_back(std::move(scene));
    }

    void RemoveCurrentScene() override {
        mPopRequested = true;
    }

    void Close() override {
        mWindowManager.GetWindow()->close();
    }

private:
    bool ProcessEvents();

    void ApplySceneChanges() {
        if (mPopRequested) {
            if (!mScenes.empty()) {
                mScenes.pop_back();
            }
            mPopRequested = false;
        }

        for (auto& scene : mNewScenes) {
            mScenes.push_back(std::move(scene));
        }
        mNewScenes.clear();
    }

    std::vector<std::shared_ptr<SceneView<Components...>>> mScenes;
    std::vector<std::shared_ptr<SceneView<Components...>>> mNewScenes;
    WindowManager mWindowManager;

    bool mPopRequested = false;
};

template <typename... Components>
ECSEngine<Components...>::ECSEngine(unsigned int width, unsigned int height,
                                    const std::string& name)
    : mWindowManager(width, height, name) {}

template <typename... Components>
ECSEngine<Components...>::~ECSEngine() {}

template <typename... Components>
void ECSEngine<Components...>::Run() {
    auto window = mWindowManager.GetWindow();

    ApplySceneChanges();

    while (window->isOpen() && !mScenes.empty()) {
        if (!ProcessEvents()) {
            break;
        }

        window->clear(sf::Color::Black);

        const auto currentScene = mScenes.back();
        const tSceneReturn result = currentScene->Run(this);

        if (result == kSceneDone) {
            mPopRequested = true;
        }

        ApplySceneChanges();
        window->display();
    }
}

template <typename... Components>
bool ECSEngine<Components...>::ProcessEvents() {
    auto window = mWindowManager.GetWindow();

    if (mScenes.empty()) {
        return window->isOpen();
    }

    auto& entities = mScenes.back()->GetEntityManager();

    // Before processing new events, preserve the keyboard state from the previous frame.
    for (const Entity& entity : entities) {
        const EntityID eid = entity.GetID();

        if (!entities.IsValid(eid) || !entities.template HasComponent<InputComponent>(eid)) {
            continue;
        }

        auto& input = entities.template GetComponent<InputComponent>(eid);
        input.lastKeydown = input.keydown;
    }

    // helper used by both KeyPressed and KeyReleased
    const auto setKeyState = [&entities](sf::Keyboard::Scancode scancode, bool isPressed) {
        const size_t keyIndex = static_cast<size_t>(scancode);

        for (const Entity& entity : entities) {
            const EntityID eid = entity.GetID();

            if (!entities.IsValid(eid) || !entities.template HasComponent<InputComponent>(eid)) {
                continue;
            }

            auto& input = entities.template GetComponent<InputComponent>(eid);

            if (keyIndex < input.keydown.size()) {
                input.keydown.set(keyIndex, isPressed);
            }
        }
    };


    while (const auto event = window->pollEvent()) {
        if (event->template is<sf::Event::Closed>()) {
            window->close();
            return false;
        }

        if (const auto* keyPressed = event->template getIf<sf::Event::KeyPressed>()) {
            const size_t keyIndex = static_cast<size_t>(keyPressed->scancode);
            bool wasDown = false;

            // Ignore repeated KeyPressed events while a key is held.
            for (const Entity& entity : entities) {
                const EntityID eid = entity.GetID();

                if (entities.IsValid(eid) &&
                    entities.template HasComponent<InputComponent>(eid)) {
                    const auto& input = entities.template GetComponent<InputComponent>(eid);
                    wasDown = keyIndex < input.keydown.size() && input.keydown[keyIndex];
                    break;
                }
            }

            setKeyState(keyPressed->scancode, true);

            if (!wasDown && keyPressed->scancode == sf::Keyboard::Scancode::R) {
                for (const Entity& entity : entities) {
                    const EntityID eid = entity.GetID();

                    if (!entities.IsValid(eid) ||
                        !entities.template HasComponent<RespawnComponent>(eid) ||
                        !entities.template HasComponent<LocationComponent>(eid)) {
                        continue;
                    }

                    const auto& respawn =
                        entities.template GetComponent<RespawnComponent>(eid);
                    auto& location =
                        entities.template GetComponent<LocationComponent>(eid);
                    location.loc = respawn.loc;

                    if (entities.template HasComponent<MovementComponent>(eid)) {
                        auto& movement =
                            entities.template GetComponent<MovementComponent>(eid);
                        movement.velocity = {0.0f, 0.0f};
                    }

                    if (entities.template HasComponent<CollisionComponent>(eid)) {
                        auto& collision =
                            entities.template GetComponent<CollisionComponent>(eid);
                        collision.onGround = false;
                        collision.onCeiling = false;
                        collision.onLeftWall = false;
                        collision.onRightWall = false;
                        collision.previousCollisionBox = {
                            {
                                location.loc.x + collision.collisionBox.topLeft.x,
                                location.loc.y + collision.collisionBox.topLeft.y
                            },
                            collision.collisionBox.width,
                            collision.collisionBox.height
                        };
                    }
                }
            }
        } else if (const auto* keyReleased = event->template getIf<sf::Event::KeyReleased>()) {
            setKeyState(keyReleased->scancode, false);
        }
    }
    return true;
}

}  // namespace ECSEngine

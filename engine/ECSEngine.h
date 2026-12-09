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
#include "Respawn.h"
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
        ++mScenesToPop;
    }

    void Close() override {
        mWindowManager.GetWindow()->close();
    }

private:
    bool ProcessEvents();

    void ApplySceneChanges() {
        bool revealedScene = false;
        while (mScenesToPop > 0 && !mScenes.empty()) {
            mScenes.pop_back();
            --mScenesToPop;
            revealedScene = true;
        }

        // Inactive scenes do not receive key-release events. Clear stale input
        // when a pause or game scene is removed and the scene below is revealed.
        if (revealedScene && !mScenes.empty()) {
            auto& entities = mScenes.back()->GetEntityManager();
            for (const Entity& entity : entities) {
                const auto id = entity.GetID();
                if (entities.IsValid(id) &&
                    entities.template HasComponent<InputComponent>(id)) {
                    auto& input = entities.template GetComponent<InputComponent>(id);
                    input.keydown.reset();
                    input.lastKeydown.reset();
                }
            }
        }

        for (auto& scene : mNewScenes) {
            mScenes.push_back(std::move(scene));
        }
        mNewScenes.clear();
    }

    std::vector<std::shared_ptr<SceneView<Components...>>> mScenes;
    std::vector<std::shared_ptr<SceneView<Components...>>> mNewScenes;
    WindowManager mWindowManager;

    std::size_t mScenesToPop{0};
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
            ++mScenesToPop;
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

        // AI-assisted: resize the viewport while keeping the camera coordinates fixed.
        if (event->template is<sf::Event::Resized>()) {
            mWindowManager.UpdateViewport();
        }

        if (const auto* keyPressed = event->template getIf<sf::Event::KeyPressed>()) {
            setKeyState(keyPressed->scancode, true);
        } else if (const auto* keyReleased = event->template getIf<sf::Event::KeyReleased>()) {
            setKeyState(keyReleased->scancode, false);
        }
    }
    return true;
}

}  // namespace ECSEngine

#pragma once

#include <functional>
#include <utility>

#include "GameSystems.h"

namespace Game {

template <typename... Components>
class GameSceneSystem : public ECSEngine::System<Components...> {
public:
    using PauseAction = std::function<void(ECSEngine::EngineView<Components...>*)>;

    explicit GameSceneSystem(PauseAction showPause) : mShowPause(std::move(showPause)) {}

    const std::string& GetName() const override {
        static const std::string name("GameSceneSystem");
        return name;
    }

    ECSEngine::tSystemReturn Run(ECSEngine::EngineView<Components...>* engine,
                                 ECSEngine::SceneView<Components...>* sceneView) override {
        auto& entities = sceneView->GetEntityManager();
        const auto sceneID = FindSceneEntity(entities);
        if (sceneID == ECSEngine::EntityManager<Components...>::kNullComponent) {
            return ECSEngine::kContinue;
        }

        auto& scene = entities.template GetComponent<ECSEngine::SceneComponent>(sceneID);
        const auto& session = entities.template GetComponent<GameSessionComponent>(sceneID);
        if (!entities.IsValid(session.player) ||
            !entities.template HasComponent<ECSEngine::InputComponent>(session.player)) {
            return ECSEngine::kContinue;
        }

        auto& input = entities.template GetComponent<ECSEngine::InputComponent>(session.player);
        if (scene.mode == ECSEngine::SceneMode::Won &&
            Pressed(input, ECSEngine::Key::Enter)) {
            return ECSEngine::kExit;
        }
        if (scene.mode == ECSEngine::SceneMode::Playing && PausePressed(input)) {
            mShowPause(engine);
            input.keydown.reset();
            input.lastKeydown.reset();
        }
        return ECSEngine::kContinue;
    }

private:
    PauseAction mShowPause;
};

template <typename... Components>
class StartMenuSystem : public ECSEngine::System<Components...> {
public:
    using StartAction = std::function<void(ECSEngine::EngineView<Components...>*)>;

    explicit StartMenuSystem(StartAction startGame) : mStartGame(std::move(startGame)) {}

    const std::string& GetName() const override {
        static const std::string name("StartMenuSystem");
        return name;
    }

    ECSEngine::tSystemReturn Run(ECSEngine::EngineView<Components...>* engine,
                                 ECSEngine::SceneView<Components...>* scene) override {
        auto& entities = scene->GetEntityManager();
        for (const auto& entity : entities) {
            const auto id = entity.GetID();
            if (!entities.IsValid(id) ||
                !entities.template HasComponent<ECSEngine::InputComponent>(id)) {
                continue;
            }
            const auto& input =
                entities.template GetComponent<ECSEngine::InputComponent>(id);
            if (Pressed(input, ECSEngine::Key::Escape)) {
                engine->Close();
                break;
            }
            if (Pressed(input, ECSEngine::Key::Enter)) {
                mStartGame(engine);
                break;
            }
        }

        auto& windowManager = scene->GetWindowManager();
        auto window = windowManager.GetWindow();
        const auto bounds = windowManager.GetWindowBounds();
        OverlaySystem<Components...>::DrawCentered(
            *window, "THE", bounds.width, bounds.height / 2.0f - 126.0f, 4,
            sf::Color(220, 32, 42));
        OverlaySystem<Components...>::DrawCentered(
            *window, "UPSIDE DOWN", bounds.width, bounds.height / 2.0f - 78.0f, 4,
            sf::Color(220, 32, 42));
        OverlaySystem<Components...>::DrawCentered(
            *window, "ENTER TO START", bounds.width, bounds.height / 2.0f - 18.0f, 3,
            sf::Color::White);
        OverlaySystem<Components...>::DrawCentered(
            *window, "ESC TO EXIT", bounds.width,
            bounds.height / 2.0f + 36.0f, 1, sf::Color(130, 205, 255));
        return ECSEngine::kContinue;
    }

private:
    StartAction mStartGame;
};

template <typename... Components>
class PauseSystem : public ECSEngine::System<Components...> {
public:
    const std::string& GetName() const override {
        static const std::string name("PauseSystem");
        return name;
    }

    ECSEngine::tSystemReturn Run(ECSEngine::EngineView<Components...>* engine,
                                 ECSEngine::SceneView<Components...>* scene) override {
        auto& entities = scene->GetEntityManager();
        for (const auto& entity : entities) {
            const auto id = entity.GetID();
            if (!entities.IsValid(id) ||
                !entities.template HasComponent<ECSEngine::InputComponent>(id)) {
                continue;
            }
            const auto& input =
                entities.template GetComponent<ECSEngine::InputComponent>(id);
            if (Pressed(input, ECSEngine::Key::Escape)) {
                // Remove the pause scene and the game scene, revealing the menu.
                engine->RemoveCurrentScene();
                engine->RemoveCurrentScene();
                break;
            }
            if (Pressed(input, ECSEngine::Key::R)) {
                engine->RemoveCurrentScene();
                break;
            }
        }

        auto& windowManager = scene->GetWindowManager();
        auto window = windowManager.GetWindow();
        const auto bounds = windowManager.GetWindowBounds();
        OverlaySystem<Components...>::DrawCentered(
            *window, "PAUSED", bounds.width, bounds.height / 2.0f - 36.0f, 4,
            sf::Color::White);
        OverlaySystem<Components...>::DrawCentered(
            *window, "R TO RESUME", bounds.width, bounds.height / 2.0f + 24.0f, 2,
            sf::Color(130, 205, 255));
        OverlaySystem<Components...>::DrawCentered(
            *window, "ESC FOR MAIN MENU", bounds.width, bounds.height / 2.0f + 52.0f, 1,
            sf::Color(220, 180, 210));
        return ECSEngine::kContinue;
    }
};

}  // namespace Game

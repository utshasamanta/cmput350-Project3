#pragma once

#include <memory>

#include "EntityManager.h"
#include "SystemManager.h"
#include "WindowManager.h"

namespace ECSEngine {

template <typename... Components>
class EngineView;

template <typename... Components>
class ECSEngine;

enum tSceneReturn {
    kSceneContinue,
    kSceneDone
};


template <typename... Components>
class SceneView {
public:
    virtual ~SceneView() = default;
    virtual EntityManager<Components...>& GetEntityManager() = 0;
    virtual SystemManager<Components...>& GetSystemManager() = 0;
    virtual WindowManager& GetWindowManager() = 0;
    virtual tSceneReturn Run(EngineView<Components...>* engine) = 0;
};


template <typename... Components>
class ECSScene : public SceneView<Components...> {
public:
    EntityManager<Components...>& GetEntityManager() override {
        return mEntityManager;
    }

    WindowManager& GetWindowManager() override {
        return mWindowManager;
    }

    SystemManager<Components...>& GetSystemManager() override {
        return mSystemManager;
    }

    tSceneReturn Run(EngineView<Components...>* engine) override {
        const tSystemReturn result = mSystemManager.Run(engine, this);

        if (result == kExit) {
            return kSceneDone;
        }

        return kSceneContinue;
    }

private:
    template <typename...>
    friend class ECSEngine;

    explicit ECSScene(const std::shared_ptr<sf::RenderWindow>& window)
        : mWindowManager(window) {}
    

    EntityManager<Components...> mEntityManager;
    SystemManager<Components...> mSystemManager;
    WindowManager mWindowManager;
};

}
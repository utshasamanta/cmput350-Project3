#pragma once

#include <algorithm>
#include <array>
#include <type_traits>
#include <vector>

#include "AnimationComponent.h"
#include "CameraComponent.h"
#include "EntityManager.h"
#include "LocationComponent.h"
#include "SceneComponent.h"
#include "SpriteComponent.h"
#include "SystemManager.h"

namespace ECSEngine {

template <typename... Components>
class SpriteSystem : public System<Components...> {
public:
    const std::string& GetName() const override {
        static const std::string name("SpriteSystem");
        return name;
    }

    tSystemReturn Run(EngineView<Components...>* engine, SceneView<Components...>* scene) override {
        auto& entities = engine->GetEntityManager();
        auto& sprites = engine->GetSpriteManager();
        auto& windowManager = engine->GetWindowManager();
        auto window = windowManager.GetWindow();

        struct DrawItem {
            int layer;
            const sf::Texture* texture;
            ShaderID shader;
            std::array<sf::Vertex, 6> vertices;
        };
        std::vector<DrawItem> items;

        for (const Entity& entity : entities) {
            const EntityID id = entity.GetID();
            if (!entities.IsValid(id) ||
                !entities.template HasComponent<SpriteComponent>(id) ||
                !entities.template HasComponent<LocationComponent>(id)) {
                continue;
            }

            const auto& sprite = entities.template GetComponent<SpriteComponent>(id);
            const auto& location = entities.template GetComponent<LocationComponent>(id);
            SpriteID textureID = sprite.textureID;

            if constexpr ((std::is_same_v<AnimationComponent, Components> || ...)) {
                if (entities.template HasComponent<AnimationComponent>(id)) {
                    const auto& animation =
                        entities.template GetComponent<AnimationComponent>(id);
                    if (animation.frameCount > 0) {
                        textureID = animation.frames[animation.currentFrame];
                    }
                }
            }

            const auto& texture = sprites.GetTexture(textureID);
            const auto& textureRect = sprites.GetTextureRect(textureID);
            const float scale = sprite.worldSpace ? 1.0f / windowManager.GetWorldScale() : 1.0f;
            const float width = sprite.bounds.width * scale;
            const float height = sprite.bounds.height * scale;
            const Point2D worldPosition{location.loc.x + sprite.bounds.topLeft.x,
                                        location.loc.y + sprite.bounds.topLeft.y};

            Point2D screenPosition;
            if (!sprite.worldSpace) {
                screenPosition = worldPosition;
            } else if (sprite.parallaxFactor == 1.0f) {
                screenPosition = windowManager.WorldToWindow(worldPosition);
            } else {
                const auto windowBounds = windowManager.GetWindowBounds();
                const auto camera = windowManager.GetWorldCenter();
                const float parallax = sprite.parallaxFactor;
                screenPosition = {
                    (worldPosition.x - camera.x * parallax) / windowManager.GetWorldScale() +
                        windowBounds.width / 2.0f,
                    (worldPosition.y - camera.y * parallax) / windowManager.GetWorldScale() +
                        windowBounds.height / 2.0f};
            }

            const float left = screenPosition.x;
            const float top = screenPosition.y;
            const float right = left + width;
            const float bottom = top + height;
            const float txLeft = static_cast<float>(textureRect.position.x);
            const float txRight = txLeft + static_cast<float>(textureRect.size.x);
            const float tyTop = static_cast<float>(textureRect.position.y);
            const float tyBottom = tyTop + static_cast<float>(textureRect.size.y);
            const float firstX = sprite.flipHorizontal ? txRight : txLeft;
            const float secondX = sprite.flipHorizontal ? txLeft : txRight;

            DrawItem item{sprite.layer, &texture, sprite.shaderID, {}};
            const std::array<sf::Vector2f, 6> positions{{
                {left, top}, {right, top}, {right, bottom},
                {left, top}, {right, bottom}, {left, bottom}}};
            const std::array<sf::Vector2f, 6> texCoords{{
                {firstX, tyTop}, {secondX, tyTop}, {secondX, tyBottom},
                {firstX, tyTop}, {secondX, tyBottom}, {firstX, tyBottom}}};
            for (std::size_t vertex = 0; vertex < item.vertices.size(); ++vertex) {
                item.vertices[vertex].position = positions[vertex];
                item.vertices[vertex].texCoords = texCoords[vertex];
                item.vertices[vertex].color = sprite.tint;
            }
            items.push_back(item);
        }

        std::stable_sort(items.begin(), items.end(), [](const DrawItem& left, const DrawItem& right) {
            return left.layer < right.layer;
        });

        sf::VertexArray batch(sf::PrimitiveType::Triangles);
        const sf::Texture* batchTexture = nullptr;
        ShaderID batchShader = kNoShader;
        int batchLayer = 0;

        const auto flush = [&]() {
            if (batch.getVertexCount() == 0) {
                return;
            }
            sf::RenderStates states;
            states.texture = batchTexture;
            states.shader = batchShader == kNoShader
                                ? nullptr
                                : &engine->GetShaderManager().GetShader(batchShader);
            window->draw(batch, states);
            batch.clear();
        };

        for (const auto& item : items) {
            if (batch.getVertexCount() > 0 &&
                (item.layer != batchLayer || item.texture != batchTexture ||
                 item.shader != batchShader)) {
                flush();
            }
            batchLayer = item.layer;
            batchTexture = item.texture;
            batchShader = item.shader;
            for (const auto& vertex : item.vertices) {
                batch.append(vertex);
            }
        }
        flush();

        return kContinue;
    }
};

}  // namespace ECSEngine

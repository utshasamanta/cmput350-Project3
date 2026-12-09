#pragma once

#include <algorithm>
#include <array>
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

    tSystemReturn Run(EngineView<Components...>*, SceneView<Components...>* scene) override {
        auto& entities = scene->GetEntityManager();
        auto& sprites = scene->GetSpriteManager();
        auto& shaders = scene->GetShaderManager();
        auto& windowManager = scene->GetWindowManager();
        auto window = windowManager.GetWindow();

        struct DrawItem {
            int layer;
            ShaderID shader;
            const sf::IntRect* shaderRegion;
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
            SpriteID frameID = sprite.textureID;

            // AI-assisted: use the current animation frame when the sprite has one.
            const auto* animation = entities.template FindComponent<AnimationComponent>(id);
            if (animation != nullptr && animation->frameCount > 0) {
                frameID = animation->frames[animation->currentFrame];
            }

            const auto& textureRect = sprites.GetTextureRect(frameID);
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

            const sf::IntRect* shaderRegion = nullptr;
            if (sprite.shaderID != kNoShader && shaders.UsesSpriteRegion(sprite.shaderID)) {
                shaderRegion = &textureRect;
            }
            DrawItem item{sprite.layer, sprite.shaderID, shaderRegion, {}};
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

        if (items.empty()) {
            return kContinue;
        }

        std::stable_sort(items.begin(), items.end(), [](const DrawItem& left, const DrawItem& right) {
            return left.layer < right.layer;
        });

        const auto& atlas = sprites.GetTexture();
        sf::VertexArray batch(sf::PrimitiveType::Triangles);
        ShaderID batchShader = kNoShader;
        const sf::IntRect* batchRegion = nullptr;

        const auto flush = [&]() {
            if (batch.getVertexCount() == 0) {
                return;
            }
            sf::RenderStates states;
            states.texture = &atlas;
            if (batchShader != kNoShader) {
                if (batchRegion != nullptr) {
                    shaders.SetSpriteRegion(batchShader, *batchRegion, atlas.getSize());
                }
                states.shader = &shaders.GetShader(batchShader);
            }
            window->draw(batch, states);
            batch.clear();
        };

        // AI-assisted batching preserves layer order and splits draws when shader settings change.
        for (const auto& item : items) {
            if (batch.getVertexCount() > 0 &&
                (item.shader != batchShader || item.shaderRegion != batchRegion)) {
                flush();
            }
            batchShader = item.shader;
            batchRegion = item.shaderRegion;
            for (const auto& vertex : item.vertices) {
                batch.append(vertex);
            }
        }
        flush();

        return kContinue;
    }
};

}  // namespace ECSEngine

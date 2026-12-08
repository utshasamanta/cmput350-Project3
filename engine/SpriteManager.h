#pragma once

#include <cstddef>
#include <string>
#include <unordered_map>
#include <vector>

#include "MathUtil.h"
#include <SFML/Graphics/Image.hpp>
#include <SFML/Graphics/Sprite.hpp>
#include <SFML/Graphics/Texture.hpp>

namespace ECSEngine {

using SpriteID = std::size_t;

class SpriteManager {
public:
    SpriteManager() = default;
    ~SpriteManager() = default;
    // IDs belong to this manager. Register every region before calling Finalize().
    [[nodiscard]] SpriteID RegisterTexture(const std::string& texturePath, const Rect& sourceRect,
                                           unsigned int maxPackedDimension = 768U);
    void Finalize();
    // After Finalize(), returned references are valid for the lifetime of the manager.
    sf::Sprite& GetSprite(SpriteID id);
    [[nodiscard]] const sf::Texture& GetTexture() const;
    [[nodiscard]] const sf::Texture& GetTexture(SpriteID id) const;
    // Available during registration. Keep a copy if more regions may be added.
    [[nodiscard]] const sf::IntRect& GetTextureRect(SpriteID id) const;

private:
    std::unordered_map<std::string, sf::Image> mSourceImages;
    std::unordered_map<std::string, SpriteID> mRegisteredRegions;
    sf::Image mAtlasImage;
    sf::Texture mAtlasTexture;
    std::vector<sf::IntRect> mTextureRects;
    std::vector<sf::Sprite> mSprites;
    unsigned int mAtlasLimit{0};
    unsigned int mPackX{2};
    unsigned int mPackY{2};
    unsigned int mRowHeight{0};
    unsigned int mUsedWidth{0};
    unsigned int mUsedHeight{0};
    bool mFinalized{false};
};

}  // namespace ECSEngine
